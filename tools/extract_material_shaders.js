// Extract original static-lightmap base-pass GLSL per material from RefShaderCache-PC-OpenGL.upk.
// node tools/extract_material_shaders.js CookedLinux outdir M_Name [M_Name...]
const fs = require('fs'), path = require('path'), assert = require('assert');
const {load} = require('./inspect_package');

function nameIndex(p, wanted) {
    for (let i = 0; ; i++) {
        let n; try { n = p.fname(BigInt(i)); } catch { break; }
        if (n === wanted) return BigInt(i);
    }
    throw Error('Missing name ' + wanted);
}

function isNameRecord(b, q) {
    const len = b.readInt32LE(q);
    if (len < 4 || len > 96 || q < 16 || b[q + 3 + len] !== 0) return 0;
    for (let i = 4; i < 3 + len; i++) if (b[q + i] < 32 || b[q + i] > 126) return 0;
    return b.compare(b, q - 16, q, q + 4 + len, q + 20 + len) === 0 ? len : 0;
}

function extract(p, material, types, factory) {
    const b = p.b, needle = Buffer.alloc(4 + material.length + 1);
    needle.writeInt32LE(material.length + 1); needle.write(material, 4, 'latin1');
    const records = [];
    for (let h = -1; (h = b.indexOf(needle, h + 1)) >= 0;) if (isNameRecord(b, h)) records.push(h);
    assert(records.length, 'No shader map for ' + material);
    const vf = Buffer.alloc(8); vf.writeBigUInt64LE(factory);
    const out = [];
    for (const at of records) {
        let start = at - 1;
        while (start > at - 400000 && !isNameRecord(b, start)) start--;
        const shaders = {};
        for (const [key, type] of Object.entries(types)) {
            const v = Buffer.alloc(8); v.writeBigUInt64LE(type);
            // Mesh shader maps list [type][id][type] entries, then their vertex factory name.
            let chosen = null;
            for (let q = start; (q = b.indexOf(v, q + 1)) >= 0 && q < at;) {
                if (b.readBigUInt64LE(q + 24) !== type) continue;
                let m = q + 32;
                while (m < at && b.readBigUInt64LE(m + 24) === b.readBigUInt64LE(m)) m += 32;
                if (!b.subarray(m, m + 8).equals(vf)) { q += 31; continue; }
                assert(!chosen, 'Duplicate ' + key + ' for ' + material);
                chosen = b.subarray(q + 8, q + 24);
            }
            if (!chosen) continue;
            const record = Buffer.concat([v, chosen]);
            let r = -1;
            for (let s = -1; (s = b.indexOf(record, s + 1)) >= 0;) if (b.indexOf('#version 120', s, 'latin1') - s < 2000) { r = s; break; }
            assert(r >= 0, 'No shader record for ' + key);
            const g = b.indexOf('#version 120', r, 'latin1'), e = b.indexOf('#define CORE_SHADER', g, 'latin1');
            assert(e > g, 'No GLSL end for ' + key);
            shaders[key] = {id: chosen.toString('hex'), glsl: b.toString('latin1', g, e)};
        }
        out.push({offset: at, start, shaders});
    }
    return out;
}

if (require.main === module) {
    const args = process.argv.slice(2);
    // --unlit FVertexFactory: unlit base pass (e.g. particles with FParticleDynamicParameterVertexFactory).
    const unlit = args[0] === '--unlit' ? args.splice(0, 2)[1] : null;
    const [root, outdir, ...materials] = args;
    assert(root && outdir && materials.length, 'Usage: extract_material_shaders.js [--unlit FVertexFactory] CookedLinux outdir M_Name...');
    const p = load(path.join(root, 'RefShaderCache-PC-OpenGL.upk'), '/tmp/mn9-lzo-block');
    // The tutorial levels contain no SkyLight actor.
    const types = unlit ? {
        pixel: nameIndex(p, 'TBasePassPixelShaderFNoLightMapPolicyNoSkyLight'),
        vertex: nameIndex(p, 'TBasePassVertexShaderFNoLightMapPolicyFNoDensityPolicy'),
    } : {
        pixel: nameIndex(p, 'TBasePassPixelShaderFDirectionalLightMapTexturePolicyNoSkyLight'),
        vertex: nameIndex(p, 'TBasePassVertexShaderFDirectionalLightMapTexturePolicyFNoDensityPolicy'),
        lightPixel: nameIndex(p, 'TLightPixelShaderFDirectionalLightPolicyFNoStaticShadowingPolicy'),
        lightVertex: nameIndex(p, 'TLightVertexShaderFDirectionalLightPolicyFNoStaticShadowingPolicy'),
        sdfPixel: nameIndex(p, 'TLightPixelShaderFDirectionalLightPolicyFSignedDistanceFieldShadowTexturePolicy'),
        sdfVertex: nameIndex(p, 'TLightVertexShaderFDirectionalLightPolicyFSignedDistanceFieldShadowTexturePolicy'),
    };
    const factory = nameIndex(p, unlit || 'FLocalVertexFactory');
    fs.mkdirSync(outdir, {recursive: true});
    for (const m of materials) {
        let maps;
        try { maps = extract(p, m, types, factory); } catch (e) { console.log(m, 'FAILED', e.message); continue; }
        maps.forEach((map, i) => {
            for (const [k, s] of Object.entries(map.shaders))
                fs.writeFileSync(path.join(outdir, `${m}${maps.length > 1 ? '.' + i : ''}.${k}.glsl`), s.glsl);
            console.log(m, 'map', i, Object.entries(map.shaders).map(([k, s]) => k + ' ' + s.id).join(' | ') || 'no static lightmap shaders');
        });
    }
}
module.exports = {extract};
