#!/usr/bin/env node
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');

const root = path.resolve(__dirname, '..');
const languages = ['fr', 'es', 'it', 'de', 'pt', 'ru', 'ja', 'ko', 'zh-Hans', 'zh-Hant'];
const labelFunctions = new Set([
  'pause_main_label', 'pause_tab_label', 'pause_cheat_label', 'pause_graphics_label',
  'pause_button_label', 'pause_performance_label', 'input_action_name', 'input_pad_name',
]);
const displayMenuKeys = new Map([
  ['pause_setting_label', new Set(['Render resolution', 'Display mode'])],
  ['menu_setting_value', new Set(['Fullscreen', 'Windowed'])],
]);
const composedFunctions = new Set(['post_ex_stats', 'post_label_quads', 'ex_mode_text_quads']);
const textTables = new Set(['help_entries']);
const printfField = /%(?:\d+\$)?[-+ #0']*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:hh|ll|[hljztL])?[diuoxXfFeEgGaAcspn%]/;
const visibleCalls = /^(?:menu_(?:label|text|text_fit|text_alpha|text_rgb|art_text|control_label|guide)|game_text|ex_label|post_(?:label|text)|control_label|hud_text|hud_draw_notice|challenge_(?:text_centered|label)|language_(?:text|lookup))$/;
const wholeFiles = new Set(['control_menu.h']);
const neutralLabels = new Set(['MSAA', 'FPS', 'LB', 'RB', 'LT', 'RT', 'L3', 'R3', 'L', 'R', 'MIGHTY NO. 9']);

function catalog(bytes) {
  assert(bytes.length >= 12 && bytes.subarray(0, 8).equals(Buffer.from([77,78,76,67,1,0,0,0])), 'Invalid catalogue header');
  const result = new Map();
  let offset = 12;
  const count = bytes.readUInt32LE(8);
  assert(count <= (bytes.length - 12) / 8, 'Invalid catalogue count');
  for (let index = 0; index < count; index++) {
    const pair = [];
    for (let side = 0; side < 2; side++) {
      assert(offset + 4 <= bytes.length, 'Truncated catalogue length');
      const length = bytes.readUInt32LE(offset);
      offset += 4;
      assert(length <= bytes.length - offset, 'Truncated catalogue string');
      pair.push(new TextDecoder('utf-8', {fatal: true}).decode(bytes.subarray(offset, offset + length)));
      offset += length;
    }
    result.set(pair[0], pair[1]);
  }
  assert.equal(offset, bytes.length, 'Trailing catalogue bytes');
  return result;
}

function exAssetStrings(bytes, file) {
  assert(bytes.length >= 12 && bytes.toString('ascii', 0, 4) === 'MNEX', 'Invalid EX text header');
  const version = bytes.readUInt32LE(4), count = bytes.readUInt32LE(8);
  assert((version === 1 || version === 2) && count > 0 && count <= 52, 'Invalid EX text version/count');
  let offset = 12;
  const entries = [];
  function text(reference) {
    assert(offset + 4 <= bytes.length, 'Truncated EX text length');
    const length = bytes.readUInt32LE(offset);
    offset += 4;
    assert(length > 0 && length <= 4096 && length <= bytes.length - offset, 'Invalid EX text length');
    assert.equal(bytes[offset + length - 1], 0, 'Missing EX text terminator');
    const value = new TextDecoder('utf-8', {fatal: true}).decode(bytes.subarray(offset, offset + length - 1));
    assert(!value.includes('\0'), 'Embedded EX text terminator');
    if (value.trim()) entries.push({text: value, file, reference});
    offset += length;
  }
  for (let challenge = 1; challenge <= count; challenge++)
    for (const field of ['name', 'success', 'failure', 'special']) text(`challenge.${challenge}.${field}`);
  if (version === 2) {
    assert(offset + 4 <= bytes.length, 'Truncated EX label count');
    const labels = bytes.readUInt32LE(offset);
    offset += 4;
    assert(labels <= 8, 'Invalid EX label count');
    for (let label = 0; label < labels; label++) {
      assert(offset + 20 <= bytes.length, 'Truncated EX label layout');
      offset += 20;
      text(`label.${label}`);
    }
  }
  assert.equal(offset, bytes.length, 'Trailing EX text bytes');
  return {version, challenges: count, entries};
}

function tipAssetStrings(bytes, file) {
  let offset = 0;
  function take(length) {
    assert(Number.isSafeInteger(length) && length >= 0 && length <= bytes.length - offset, 'Truncated menu metadata');
    const value = bytes.subarray(offset, offset + length);
    offset += length;
    return value;
  }
  const header = take(32);
  assert(header.toString('ascii', 0, 4) === 'MN9P' && header.readUInt32LE(4) === 2, 'Unsupported menu metadata');
  const textures = header.readUInt32LE(8), fonts = header.readUInt32LE(24), tips = header.readUInt32LE(28);
  assert(textures > 0 && textures <= 1024 && fonts <= 8 && tips <= 64, 'Invalid menu metadata counts');
  for (let texture = 0; texture < textures; texture++) take(take(12).readUInt32LE(8));
  take(header.readUInt32LE(12) * 32);
  take(header.readUInt32LE(16) * 80);
  take(header.readUInt32LE(20) * 44);
  for (let font = 0; font < fonts; font++) take(take(28).readUInt32LE(24) * 12);
  const entries = [];
  let pages = 0;
  for (let tip = 0; tip < tips; tip++) {
    const record = take(52), terminator = record.subarray(0, 48).indexOf(0);
    assert(terminator >= 0, 'Unterminated menu tip title');
    const title = new TextDecoder('utf-8', {fatal: true}).decode(record.subarray(0, terminator));
    const count = record.readUInt32LE(48);
    assert(title && count > 0 && count <= 10, 'Invalid menu tip title/page count');
    entries.push({text: title, file, reference: `tip.${tip}.title`});
    for (let page = 0; page < count; page++) {
      take(take(8).readUInt32LE(4));
      entries.push({text: `Tip:${title}:${page}`, file, reference: `tip.${tip}.page.${page}`});
      pages++;
    }
  }
  assert.equal(offset, bytes.length, 'Trailing menu metadata bytes');
  return {version: 2, tips, pages, entries};
}

function assetReader(bytes) {
  let offset = 0;
  return {
    take(length) {
      assert(Number.isSafeInteger(length) && length >= 0 && length <= bytes.length - offset, 'Truncated asset metadata');
      const value = bytes.subarray(offset, offset + length);
      offset += length;
      return value;
    },
    word() { return this.take(4).readUInt32LE(); },
    text(length, maximum) {
      assert(length > 0 && length <= maximum, 'Invalid asset string length');
      const value = this.take(length);
      assert.equal(value[length - 1], 0, 'Missing asset string terminator');
      assert(!value.subarray(0, -1).includes(0), 'Embedded asset string terminator');
      return new TextDecoder('utf-8', {fatal: true}).decode(value.subarray(0, -1));
    },
    fixedText(length, encoding = 'utf-8') {
      const value = this.take(length), end = value.indexOf(0);
      assert(end >= 0, 'Unterminated fixed asset string');
      if (encoding === 'windows-1252') {
        const high = [0x20ac, 0x81, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021,
          0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0x8d, 0x17d, 0x8f,
          0x90, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
          0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0x9d, 0x17e, 0x178];
        return Array.from(value.subarray(0, end), byte =>
          String.fromCodePoint(byte >= 0x80 && byte < 0xa0 ? high[byte - 0x80] : byte)).join('');
      }
      return new TextDecoder(encoding, {fatal: true}).decode(value.subarray(0, end));
    },
    finish() { assert.equal(offset, bytes.length, 'Trailing asset metadata'); },
    remaining() { return bytes.length - offset; },
  };
}

function frontendAssetStrings(bytes, file) {
  const reader = assetReader(bytes);
  assert.equal(reader.take(4).toString('ascii'), 'MN9T');
  const version = reader.word(), textures = reader.word();
  assert(version >= 5 && version <= 7 && textures === 27, 'Unsupported frontend metadata');
  for (let texture = 0; texture < textures; texture++) {
    const record = reader.take(44), width = record.readUInt32LE(32), height = record.readUInt32LE(36);
    const size = record.readUInt32LE(40);
    assert(width > 0 && height > 0 && width <= 2048 && height <= 2048 && size === width * height * 4);
    reader.take(size);
  }
  const entries = [], count = version >= 6 ? 5 + (version >= 7 ? 14 : 0) : 0;
  for (let index = 0; index < count; index++) {
    const text = reader.text(reader.word(), 2048);
    if (text.trim() && index !== 7 && index !== 15)
      entries.push({text, file, reference: index < 5 ? `opening.${index}` : `title.${index - 5}`});
  }
  reader.finish();
  return {version, fields: count, unusedFields: version >= 7 ? ['title.2', 'title.10'] : [], entries};
}

function resultAssetStrings(bytes, file) {
  const reader = assetReader(bytes), header = reader.take(24);
  assert.equal(header.toString('ascii', 0, 4), 'MN9R');
  const version = header.readUInt32LE(4), textures = header.readUInt32LE(8), frames = header.readUInt32LE(12);
  assert((version === 1 || version === 2) && textures > 0 && textures <= 64 && frames > 169 && header.readUInt32LE(16) === 79);
  for (let texture = 0; texture < textures; texture++) {
    const dimensions = reader.take(4);
    reader.take(dimensions.readUInt16LE() * dimensions.readUInt16LE(2) * 4);
  }
  function set(count) {
    const quads = reader.word();
    reader.take(count * 8);
    reader.take(quads * 64);
  }
  set(frames);
  reader.take(frames * 79 * 52);
  for (const expected of [12, 21, 80]) {
    assert.equal(reader.word(), expected, 'Invalid result frame count');
    set(expected);
  }
  const entries = [], count = version >= 2 ? reader.word() : 0;
  assert(count <= 16);
  for (let label = 0; label < count; label++) {
    const record = reader.take(20), length = record.readUInt32LE(16);
    assert(record.readUInt32LE() < textures && length < 48);
    const text = new TextDecoder('utf-8', {fatal: true}).decode(reader.take(length));
    if (text.trim()) entries.push({text, file, reference: `label.${label}`});
  }
  reader.finish();
  return {version, labels: count, entries};
}

function dialogueAssetStrings(bytes, file) {
  const reader = assetReader(bytes), header = reader.take(16);
  assert(header.toString('ascii', 0, 4) === 'MN9D' && header.readUInt32LE(4) === 1);
  const pages = header.readUInt32LE(8), messages = header.readUInt32LE(12), entries = [];
  assert(pages <= 256 && messages <= 32 && (pages > 0 || messages === 0));
  for (let page = 0; page < pages; page++) {
    reader.take(12);
    const name = reader.fixedText(32, 'windows-1252'), text = reader.fixedText(256, 'windows-1252');
    reader.fixedText(32);
    if (name.trim()) entries.push({text: name, file, reference: `page.${page}.name`});
    if (text.trim()) entries.push({text, file, reference: `page.${page}.text`});
  }
  reader.take(messages * 44);
  reader.finish();
  return {version: 1, pages, messages, empty: pages === 0, entries};
}

function labAssetStrings(bytes, file) {
  const reader = assetReader(bytes), header = reader.take(20);
  assert(header.toString('ascii', 0, 4) === 'MN9B' && header.readUInt32LE(4) === 3 &&
    header.readUInt32LE(8) === 8 && header.readUInt32LE(12) === 9);
  const pages = header.readUInt32LE(16), entries = [];
  assert(pages > 0 && pages <= 128);
  reader.take(8 * 24 + 9 * 16 + 16 + 9 * 48);
  for (let page = 0; page < pages; page++) {
    reader.take(12);
    const name = reader.fixedText(64), text = reader.fixedText(512);
    reader.fixedText(32);
    if (name.trim()) entries.push({text: name, file, reference: `page.${page}.name`});
    if (text.trim()) entries.push({text, file, reference: `page.${page}.text`});
  }
  reader.finish();
  return {version: 3, pages, entries};
}

function postAssetStrings(bytes, file) {
  const reader = assetReader(bytes), magic = reader.take(4).toString('ascii'), count = reader.word(), entries = [];
  let pages = 0;
  function page(reference) {
    reader.take(12);
    const name = reader.text(reader.word(), 4096), text = reader.text(reader.word(), 4096);
    reader.text(reader.word(), 4096);
    if (name.trim()) entries.push({text: name, file, reference: `${reference}.name`});
    if (text.trim()) entries.push({text, file, reference: `${reference}.text`});
    pages++;
  }
  if (magic === 'MN9S') {
    assert(count >= 3 && count <= 5, 'Unsupported Ray card');
    reader.take(56 * 56 * 4 + 440 * 316 * 4);
    const title = reader.fixedText(64);
    if (count >= 5 && title.trim()) entries.push({text: title, file, reference: 'title'});
    if (count >= 4) for (let group = 0; group < 2; group++) {
      const total = reader.word();
      assert(total <= 128);
      for (let index = 0; index < total; index++) page(`explain.${group}.${index}`);
    }
  } else {
    assert(magic === 'MN9D' && count > 0 && count <= 32, 'Unsupported stage-select dialogue');
    for (let stage = 0; stage < count; stage++) {
      const title = reader.fixedText(64);
      if (title.trim()) entries.push({text: title, file, reference: `stage.${stage}.title`});
      assert.equal(reader.word(), 1);
      page(`stage.${stage}.explain`);
      const advice = reader.word();
      assert(advice <= 128);
      for (let index = 0; index < advice; index++) page(`stage.${stage}.advice.${index}`);
    }
    if (reader.remaining()) {
      const talk = reader.word();
      assert(talk <= 128);
      for (let index = 0; index < talk; index++) page(`talk.${index}`);
    }
  }
  reader.finish();
  return {kind: magic === 'MN9S' ? 'ray-card' : 'stage-select', pages, entries};
}

function pictureAssetStrings(bytes, file) {
  const reader = assetReader(bytes), magic = reader.take(4).toString('ascii'), version = reader.word();
  const entries = [];
  if (magic === 'MN9E') {
    assert.equal(version, 3, 'Unsupported stage-script metadata');
    reader.take(640);
    const counts = Array.from({length: 13}, () => reader.word());
    assert(counts.every(count => count <= 65535) && counts[0] > 0 && counts[0] <= 128 && counts[8] > 0);
    reader.take(9 * 60);
    for (let page = 0; page < counts[0]; page++) {
      reader.take(12);
      const name = reader.fixedText(64), text = reader.fixedText(512);
      reader.fixedText(32);
      if (name.trim()) entries.push({text: name, file, reference: `page.${page}.name`});
      if (text.trim()) entries.push({text, file, reference: `page.${page}.text`});
    }
    const sizes = [620, 64, 40, 48, 32, 48, 44, 4, 84, 8, 4, 40, 48];
    for (let part = 1; part < counts.length; part++) reader.take(counts[part] * sizes[part]);
    reader.finish();
    return {version, kind: 'stage-dialogue', pages: counts[0], entries};
  }
  if (magic === 'MN9R') {
    const rows = reader.word(), units = reader.word();
    reader.take(8);
    const fonts = reader.word(), blocks = reader.word();
    assert((version === 1 || version === 2) && rows > 0 && rows <= 400000 && units <= 16000000 &&
      fonts > 0 && fonts <= 4 && blocks > 0 && blocks <= 16, 'Invalid credits metadata');
    reader.take(rows * 24);
    reader.take(blocks * (version === 2 ? 8 : 4));
    for (let font = 0; font < fonts; font++) {
      const record = reader.take(28), glyphs = record.readUInt32LE(24);
      assert(glyphs > 0 && glyphs <= 65535, 'Invalid credits font');
      reader.take(glyphs * 12);
    }
    reader.take(units * 4);
    reader.finish();
    return {version, kind: 'source-credits', rows, entries};
  }
  assert(magic === 'MN9P' && version === 1, 'Unsupported picture-story metadata');
  const pages = reader.word(), events = reader.word();
  reader.take(4);
  assert(pages <= 128 && events <= 1024, 'Invalid picture-story counts');
  for (let page = 0; page < pages; page++) {
    reader.take(8);
    const text = reader.fixedText(512);
    reader.fixedText(32);
    if (text.trim()) entries.push({text, file, reference: `caption.${page}`});
  }
  reader.take(events * 48);
  reader.finish();
  return {version, kind: 'captions', pages, entries};
}

function tokenize(source) {
  const pattern = /\/\*[\s\S]*?\*\/|\/\/[^\r\n]*|"(?:\\[\s\S]|[^"\\])*"|'(?:\\.|[^'\\])*'|[A-Za-z_]\w*|[^\s]/g;
  return [...source.matchAll(pattern)].filter(match => !match[0].startsWith('/*') && !match[0].startsWith('//'))
    .map(match => ({value: match[0], offset: match.index}));
}

function cString(literal) {
  return literal.slice(1, -1).replace(/\\(?:\r?\n|x[\da-fA-F]+|[0-7]{1,3}|u[\da-fA-F]{4}|U[\da-fA-F]{8}|.)/g, escape => {
    const value = escape.slice(1);
    if (value === '\n' || value === '\r\n') return '';
    if (value[0] === 'x') return String.fromCodePoint(parseInt(value.slice(1), 16));
    if (value[0] === 'u' || value[0] === 'U') return String.fromCodePoint(parseInt(value.slice(1), 16));
    if (/^[0-7]+$/.test(value)) return String.fromCodePoint(parseInt(value, 8));
    return ({n: '\n', r: '\r', t: '\t', b: '\b', f: '\f', v: '\v', a: '\x07'})[value] ?? value;
  });
}

function strings(source, file) {
  const tokens = tokenize(source), chosen = new Set();
  function closing(start, open, close) {
    let depth = 0;
    for (let index = start; index < tokens.length; index++) {
      if (tokens[index].value === open) depth++;
      if (tokens[index].value === close && --depth < 0) throw new Error('Unbalanced source');
      if (tokens[index].value === close && depth === 0) return index;
    }
    throw new Error(`Unclosed ${open} in ${file}`);
  }
  function collect(first, last, composed = false, only = null) {
    for (let index = first; index <= last; index++) {
      if (!tokens[index].value.startsWith('"')) continue;
      if (composed && printfField.test(cString(tokens[index].value))) continue;
      if (only && !only.has(cString(tokens[index].value))) continue;
      chosen.add(index);
    }
  }
  function collectPage(first, last) {
    let field = 0;
    for (let value = first + 1; value < last; value++) {
      const token = tokens[value].value;
      if (token === ',') field++;
      else if (token === '(' || token === '[' || token === '{')
        value = closing(value, token, {'(': ')', '[': ']', '{': '}'}[token]);
      else if ((field === 3 || field === 4) && token.startsWith('"')) chosen.add(value);
    }
  }
  if (wholeFiles.has(path.basename(file))) collect(0, tokens.length - 1);
  for (let index = 0; index + 1 < tokens.length; index++) {
    const name = tokens[index].value;
    if (name === 'MessagePage' && tokens[index + 2]?.value === '[') {
      const end = closing(index + 2, '[', ']');
      if (tokens[end + 1]?.value === '=' && tokens[end + 2]?.value === '{') {
        const tableEnd = closing(end + 2, '{', '}');
        for (let row = end + 3; row < tableEnd; row++) {
          if (tokens[row].value !== '{') continue;
          const rowEnd = closing(row, '{', '}');
          collectPage(row, rowEnd);
          row = rowEnd;
        }
      }
    }
    if (name === 'MessagePage' && tokens[index + 2]?.value === '=' && tokens[index + 3]?.value === '{')
      collectPage(index + 3, closing(index + 3, '{', '}'));
    if (textTables.has(name) && tokens[index + 1].value === '[') {
      const end = closing(index + 1, '[', ']');
      if (tokens[end + 1]?.value === '=' && tokens[end + 2]?.value === '{')
        collect(end + 2, closing(end + 2, '{', '}'));
    }
    const displayKeys = displayMenuKeys.get(name);
    if (tokens[index + 1].value !== '(' || (!labelFunctions.has(name) && !displayKeys && !composedFunctions.has(name) && !visibleCalls.test(name))) continue;
    const end = closing(index + 1, '(', ')');
    if (displayKeys && tokens[end + 1]?.value === '{') collect(end + 1, closing(end + 1, '{', '}'), false, displayKeys);
    else if (labelFunctions.has(name) && tokens[end + 1]?.value === '{') collect(end + 1, closing(end + 1, '{', '}'));
    else if (composedFunctions.has(name) && tokens[end + 1]?.value === '{') collect(end + 1, closing(end + 1, '{', '}'), true);
    else if (visibleCalls.test(name) && tokens[end + 1]?.value !== '{') collect(index + 2, end - 1);
  }
  const result = [];
  for (const index of chosen) {
    if (tokens[index - 1]?.value.startsWith('"')) continue;
    let text = '', next = index;
    while (tokens[next]?.value.startsWith('"')) text += cString(tokens[next++].value);
    if (!/[A-Za-z]/.test(text) || /^[\w./-]+\.(?:bin|png|txt|dat|h|c)$/.test(text)) continue;
    result.push({text, file, line: source.slice(0, tokens[index].offset).split('\n').length});
  }
  return result;
}

if (process.argv.includes('--self-test')) {
  assert.deepEqual(strings('/* menu_text("Ignore"); */ menu_text("Go " "Back", 0);', 'test.c').map(entry => entry.text), ['Go Back']);
  assert.deepEqual(strings('game_text(font, 0, "AUTOSAVED"); menu_text_fit("Restore defaults", 0);', 'test.c').map(entry => entry.text), ['AUTOSAVED', 'Restore defaults']);
  assert.deepEqual(strings('snprintf(line, sizeof(line), "%s %d", language_text("Score"), score); language_lookup("Time", 4, &length);', 'test.c').map(entry => entry.text), ['Score', 'Time']);
  assert.deepEqual(strings('void post_ex_stats(void) { const char *labels[]={"Stages cleared", "S ranks"}; snprintf(line, sizeof(line), "%llu", score); snprintf(line, sizeof(line), "No record yet"); }', 'test.c').map(entry => entry.text), ['Stages cleared', 'S ranks', 'No record yet']);
  assert.deepEqual(strings('post_text(art, out, "Start!", 0); menu_guide(art, out, "Back", "L / R: Mode");', 'test.c').map(entry => entry.text), ['Start!', 'Back', 'L / R: Mode']);
  assert.deepEqual(strings('const HelpEntry help_entries[2] = {{"[Jump]Jump", 3000}, {"Destroy all enemies!", 6000}};', 'test.c').map(entry => entry.text), ['[Jump]Jump', 'Destroy all enemies!']);
  assert.deepEqual(strings('const MessagePage pages[1] = {{MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White", "Hello " "there!", "voice_cue"}};', 'test.c').map(entry => entry.text), ['Dr. White', 'Hello there!']);
  assert.deepEqual(strings('static char *pause_tab_label(int tab) { const char *labels[]={"General", "Tips"}; return labels[tab]; }', 'test.c').map(entry => entry.text), ['General', 'Tips']);
  assert.deepEqual(strings('static char *pause_setting_label(int row) { const char *labels[]={"Bloom", "Render resolution", "Display mode"}; return labels[row]; }', 'test.c').map(entry => entry.text), ['Render resolution', 'Display mode']);
  assert.deepEqual(strings('static char *menu_setting_value(int item) { return item == 0 ? "English" : fullscreen ? "Fullscreen" : "Windowed"; }', 'test.c').map(entry => entry.text), ['Fullscreen', 'Windowed']);
  assert.deepEqual(strings('#include "input_bindings.h"\nconst char *message="Binding changed";', 'control_menu.h').map(entry => entry.text), ['Binding changed']);
  assert.equal(cString('"Line\\n\\x41\\101"'), 'Line\nAA');
  const empty = Buffer.from([77,78,76,67,1,0,0,0,0,0,0,0]);
  assert.equal(catalog(empty).size, 0);
  assert.throws(() => catalog(empty.subarray(0, 11)));
  assert.throws(() => catalog(Buffer.concat([empty, Buffer.from([0])])));
  const exHeader = Buffer.from([77, 78, 69, 88, 1, 0, 0, 0, 1, 0, 0, 0]);
  const exFields = ['Target practice', 'Defeat every enemy', '', 'No special rules'].flatMap(text => {
    const value = Buffer.from(text + '\0'), length = Buffer.alloc(4);
    length.writeUInt32LE(value.length);
    return [length, value];
  });
  const exFixture = Buffer.concat([exHeader, ...exFields]);
  assert.deepEqual(exAssetStrings(exFixture, 'ex-text.bin').entries.map(entry => entry.text),
    ['Target practice', 'Defeat every enemy', 'No special rules']);
  assert.throws(() => exAssetStrings(exFixture.subarray(0, -1), 'ex-text.bin'));
  assert.throws(() => exAssetStrings(Buffer.concat([exFixture, Buffer.from([0])]), 'ex-text.bin'));
  const exVersionTwo = Buffer.from(exFixture);
  exVersionTwo.writeUInt32LE(2, 4);
  assert.equal(exAssetStrings(Buffer.concat([exVersionTwo, Buffer.alloc(4)]), 'ex-text.bin').version, 2);
  const tipHeader = Buffer.alloc(32);
  tipHeader.write('MN9P'); tipHeader.writeUInt32LE(2, 4); tipHeader.writeUInt32LE(1, 8); tipHeader.writeUInt32LE(1, 28);
  const tipTexture = Buffer.alloc(16);
  tipTexture.writeUInt16LE(1); tipTexture.writeUInt16LE(1, 2); tipTexture.writeUInt32LE(4, 8);
  const tipRecord = Buffer.alloc(52);
  tipRecord.write('Screen Display 1'); tipRecord.writeUInt32LE(1, 48);
  const tipPage = Buffer.alloc(8);
  tipPage.writeUInt32LE(4, 4);
  const tipFixture = Buffer.concat([tipHeader, tipTexture, tipRecord, tipPage, Buffer.from('text')]);
  assert.deepEqual(tipAssetStrings(tipFixture, 'menu.bin').entries.map(entry => entry.text),
    ['Screen Display 1', 'Tip:Screen Display 1:0']);
  assert.throws(() => tipAssetStrings(tipFixture.subarray(0, -1), 'menu.bin'));
  assert.throws(() => tipAssetStrings(Buffer.concat([tipFixture, Buffer.from([0])]), 'menu.bin'));
  const frontendHeader = Buffer.alloc(12);
  frontendHeader.write('MN9T'); frontendHeader.writeUInt32LE(7, 4); frontendHeader.writeUInt32LE(27, 8);
  const frontendTexture = Buffer.alloc(48);
  frontendTexture.writeUInt32LE(1, 32); frontendTexture.writeUInt32LE(1, 36); frontendTexture.writeUInt32LE(4, 40);
  const frontendText = Buffer.from([2, 0, 0, 0, 65, 0]);
  const frontendFixture = Buffer.concat([frontendHeader, ...Array(27).fill(frontendTexture), ...Array(19).fill(frontendText)]);
  assert.equal(frontendAssetStrings(frontendFixture, 'frontend.bin').entries.length, 17);
  assert.throws(() => frontendAssetStrings(frontendFixture.subarray(0, -1), 'frontend.bin'));
  const pictureFixture = Buffer.alloc(20 + 552);
  pictureFixture.write('MN9P'); pictureFixture.writeUInt32LE(1, 4); pictureFixture.writeUInt32LE(1, 8);
  pictureFixture.write('A caption', 28);
  assert.equal(pictureAssetStrings(pictureFixture, 'scene.bin').entries[0].text, 'A caption');
  assert.throws(() => pictureAssetStrings(pictureFixture.subarray(0, -1), 'scene.bin'));
  const scriptFixture = Buffer.alloc(1240 + 620 + 84);
  scriptFixture.write('MN9E'); scriptFixture.writeUInt32LE(3, 4);
  scriptFixture.writeUInt32LE(1, 648); scriptFixture.writeUInt32LE(1, 680);
  scriptFixture.write('Beck', 1252); scriptFixture.write('Dialogue body', 1316);
  assert.deepEqual(pictureAssetStrings(scriptFixture, 'scene.bin').entries.map(entry => entry.text), ['Beck', 'Dialogue body']);
  assert.throws(() => pictureAssetStrings(scriptFixture.subarray(0, -1), 'scene.bin'));
  const dialogueFixture = Buffer.alloc(16 + 332);
  dialogueFixture.write('MN9D'); dialogueFixture.writeUInt32LE(1, 4); dialogueFixture.writeUInt32LE(1, 8);
  dialogueFixture.write('Beck', 28); dialogueFixture.write('Stage dialogue', 60);
  assert.equal(dialogueAssetStrings(dialogueFixture, 'dialogue.bin').entries[1].text, 'Stage dialogue');
  assert.throws(() => dialogueAssetStrings(dialogueFixture.subarray(0, -1), 'dialogue.bin'));
  dialogueFixture[65] = 0x92;
  assert.equal(dialogueAssetStrings(dialogueFixture, 'dialogue.bin').entries[1].text, 'Stage\u2019dialogue');
  const emptyDialogue = Buffer.alloc(16);
  emptyDialogue.write('MN9D'); emptyDialogue.writeUInt32LE(1, 4);
  assert.equal(dialogueAssetStrings(emptyDialogue, 'dialogue.bin').empty, true);
  assert.throws(() => dialogueAssetStrings(Buffer.concat([emptyDialogue, Buffer.alloc(1)]), 'dialogue.bin'));
  emptyDialogue.writeUInt32LE(1, 12);
  assert.throws(() => dialogueAssetStrings(emptyDialogue, 'dialogue.bin'));
  const labFixture = Buffer.alloc(804 + 620);
  labFixture.write('MN9B'); labFixture.writeUInt32LE(3, 4); labFixture.writeUInt32LE(8, 8);
  labFixture.writeUInt32LE(9, 12); labFixture.writeUInt32LE(1, 16);
  labFixture.write('Beck', 816); labFixture.write('Laboratory dialogue', 880);
  assert.equal(labAssetStrings(labFixture, 'lab-scene.bin').entries[1].text, 'Laboratory dialogue');
  assert.throws(() => labAssetStrings(labFixture.subarray(0, -1), 'lab-scene.bin'));
  function word(value) { const bytes = Buffer.alloc(4); bytes.writeUInt32LE(value); return bytes; }
  function stringField(text) { const bytes = Buffer.from(text + '\0'); return Buffer.concat([word(bytes.length), bytes]); }
  const postName = Buffer.alloc(64); postName.write('Stage name');
  const postFixture = Buffer.concat([Buffer.from('MN9D'), word(1), postName, word(1), Buffer.alloc(12),
    stringField('Beck'), stringField('Explanation'), stringField('cue'), word(0), word(0)]);
  assert.deepEqual(postAssetStrings(postFixture, 'stage-dialogue.bin').entries.map(entry => entry.text),
    ['Stage name', 'Beck', 'Explanation']);
  assert.throws(() => postAssetStrings(postFixture.subarray(0, -1), 'stage-dialogue.bin'));
  const rayFixture = Buffer.concat([Buffer.from('MN9S'), word(5), Buffer.alloc(56 * 56 * 4 + 440 * 316 * 4),
    postName, word(0), word(0)]);
  assert.equal(postAssetStrings(rayFixture, 'dlc/ray/select.bin').entries[0].text, 'Stage name');
  assert.throws(() => postAssetStrings(rayFixture.subarray(0, -1), 'dlc/ray/select.bin'));
  const resultHeader = Buffer.concat([Buffer.from('MN9R'), word(2), word(1), word(170), word(79), word(0)]);
  const resultLabel = Buffer.alloc(20); resultLabel.writeUInt32LE(4, 16);
  const resultFixture = Buffer.concat([resultHeader, Buffer.from([1, 0, 1, 0]), Buffer.alloc(4), word(0),
    Buffer.alloc(170 * 8 + 170 * 79 * 52), ...[12, 21, 80].flatMap(count => [word(count), word(0), Buffer.alloc(count * 8)]),
    word(1), resultLabel, Buffer.from('Time')]);
  assert.equal(resultAssetStrings(resultFixture, 'result.bin').entries[0].text, 'Time');
  assert.throws(() => resultAssetStrings(resultFixture.subarray(0, -1), 'result.bin'));
  const legacyResult = Buffer.from(resultFixture.subarray(0, -28)); legacyResult.writeUInt32LE(1, 4);
  assert.equal(resultAssetStrings(legacyResult, 'result.bin').labels, 0);
  assert.deepEqual(strings('static const MessagePage finish = {0, 0, 1, "Beck", "Finished!", "cue"};', 'test.c').map(entry => entry.text), ['Beck', 'Finished!']);
  console.log('translation audit: self-tests passed');
} else {
  const assets = path.resolve(process.argv.slice(2).find(argument => !argument.startsWith('--')) || path.join(root, 'build/assets'));
  const allAvailable = process.argv.includes('--all-available');
  const selected = allAvailable
    ? languages.filter(code => fs.existsSync(path.join(assets, `languages/${code}/text.bin`)))
    : fs.readFileSync(path.join(assets, 'languages/catalogs.txt'), 'utf8').trim().split(/\r?\n/);
  const catalogs = new Map(languages.filter(code => selected.includes(code))
    .map(code => [code, catalog(fs.readFileSync(path.join(assets, `languages/${code}/text.bin`)))]));
  assert(catalogs.size, 'No non-English catalogues were imported');
  const entries = new Map();
  function addEntry(entry) {
    if (!entries.has(entry.text)) entries.set(entry.text, {text: entry.text, references: []});
    entries.get(entry.text).references.push(`${entry.file}:${entry.reference ?? entry.line}`);
  }
  for (const name of fs.readdirSync(path.join(root, 'src')).sort()) {
    if (!/\.(?:c|h)$/.test(name)) continue;
    const file = `src/${name}`;
    for (const entry of strings(fs.readFileSync(path.join(root, file), 'utf8'), file)) {
      addEntry(entry);
    }
  }
  const assetInventory = [];
  if (process.argv.includes('--include-assets')) {
    const file = 'ex-text.bin', location = path.join(assets, file);
    if (fs.existsSync(location)) {
      const imported = exAssetStrings(fs.readFileSync(location), file);
      for (const entry of imported.entries) addEntry(entry);
      assetInventory.push({file, status: 'checked', version: imported.version,
        challenges: imported.challenges, nonemptyFields: imported.entries.length});
    } else assetInventory.push({file, status: 'not-present'});
    const menuFile = 'menu.bin', menuLocation = path.join(assets, menuFile);
    if (fs.existsSync(menuLocation)) {
      const imported = tipAssetStrings(fs.readFileSync(menuLocation), menuFile);
      for (const entry of imported.entries) addEntry(entry);
      assetInventory.push({file: menuFile, status: 'checked', version: imported.version,
        tips: imported.tips, pages: imported.pages});
    } else assetInventory.push({file: menuFile, status: 'not-present'});
    const frontendFile = 'frontend.bin', frontendLocation = path.join(assets, frontendFile);
    if (fs.existsSync(frontendLocation)) {
      const {entries: importedEntries, ...metadata} = frontendAssetStrings(fs.readFileSync(frontendLocation), frontendFile);
      for (const entry of importedEntries) addEntry(entry);
      assetInventory.push({file: frontendFile, status: 'checked', ...metadata});
    } else assetInventory.push({file: frontendFile, status: 'not-present'});
    const storyDirectory = path.join(assets, 'story');
    if (fs.existsSync(storyDirectory)) for (const scene of fs.readdirSync(storyDirectory).sort()) {
      const file = `story/${scene}/scene.bin`, location = path.join(assets, file);
      if (!fs.existsSync(location)) continue;
      const {entries: importedEntries, ...metadata} = pictureAssetStrings(fs.readFileSync(location), file);
      for (const entry of importedEntries) addEntry(entry);
      assetInventory.push({file, status: 'checked', ...metadata});
    }
    function remainingAssets(directory, relative = '') {
      for (const entry of fs.readdirSync(directory, {withFileTypes: true})) {
        const file = relative + entry.name, location = path.join(directory, entry.name);
        if (entry.isDirectory()) { remainingAssets(location, file + '/'); continue; }
        if (!entry.isFile() || !file.endsWith('.bin') || assetInventory.some(asset => asset.file === file)) continue;
        let parse = null;
        if (file === 'result.bin') parse = resultAssetStrings;
        else if (file === 'stage-dialogue.bin' || file === 'dlc/ray/select.bin') parse = postAssetStrings;
        else if (entry.name === 'dialogue.bin') parse = dialogueAssetStrings;
        else if (file === 'lab-scene.bin') parse = labAssetStrings;
        else if (entry.name === 'scene.bin') parse = pictureAssetStrings;
        if (!parse) continue;
        let parsed;
        try { parsed = parse(fs.readFileSync(location), file); }
        catch (error) { throw new Error(`${file}: ${error.message}`, {cause: error}); }
        const {entries: importedEntries, ...metadata} = parsed;
        for (const imported of importedEntries) addEntry(imported);
        assetInventory.push({file, status: 'checked', ...metadata});
      }
    }
    remainingAssets(assets);
    for (const file of ['result.bin', 'stage-dialogue.bin', 'lab-scene.bin', 'dlc/ray/select.bin'])
      if (!assetInventory.some(asset => asset.file === file)) assetInventory.push({file, status: 'not-present'});
    for (const file of ['story', 'stages'])
      if (!fs.existsSync(path.join(assets, file))) assetInventory.push({file: file + '/', status: 'not-present'});
  }
  const report = [...entries.values()].map(entry => ({...entry,
    missing: [...catalogs].filter(([, values]) => !values.get(entry.text)).map(([code]) => code),
    unchanged: [...catalogs].filter(([, values]) => values.get(entry.text) === entry.text).map(([code]) => code),
  })).sort((left, right) => left.text.localeCompare(right.text));
  console.log(JSON.stringify({
    scope: 'Native UI/input/help/hub/EX keys and MessagePage speaker/body fields, including scalar records. With --include-assets: EX, tips, active title/opening fields, results, lab/stage-select/Ray/gameplay dialogue and story captions. Credits metadata is structurally checked, not counted as catalogue strings. Numeric formatting and technical diagnostics are not sentence keys. Asset inventory reports absent files and unused compatibility fields. Coverage reflects the supplied export, not a full data-flow or visual/linguistic certification.',
    classifications: {
      sourceEnglish: ['Stage-select boss-description HTML/boss notices', 'Original credit headings, roles and names'],
      stableIdentifiers: ['Brand/character/rank artwork', 'Button/input tokens and language-pack names', 'Technical performance/debug counters'],
      intentionalFallbacks: ['Old image-only asset versions', 'Missing catalogue entries or language fonts', 'Asset-free desktop pixel-font UI'],
    },
    assets, selection: allAvailable ? 'available-catalogues' : 'package-manifest',
    languages: [...catalogs.keys()], checked: report.length, assetInventory,
    missing: report.filter(entry => entry.missing.length && !neutralLabels.has(entry.text)),
    neutral: report.filter(entry => neutralLabels.has(entry.text)),
    unchanged: report.filter(entry => !entry.missing.length && entry.unchanged.length),
  }, null, 2));
}