#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "audio.h"
#include "file_io.h"
#define STB_VORBIS_HEADER_ONLY
#include "third_party/stb_vorbis.c"

static void mix_equal(AudioMixer *actual, AudioMixer *expected, int frames) {
    int16_t actual_output[8192], expected_output[8192];
    assert(frames >= 0 && frames <= 4096);
    audio_mix(actual, actual_output, frames);
    audio_mix(expected, expected_output, frames);
    assert(!memcmp(actual_output, expected_output, (size_t)frames * 2 * sizeof(int16_t)));
}

static int streamed_voices(const AudioMixer *mixer) {
    int count = 0;
    for (int voice = 0; voice < AUDIO_VOICES; voice++) count += mixer->voices[voice].stream != NULL;
    return count;
}

static void stream_controls(const AudioWave *reference) {
    assert(reference->pcm);
    AudioWave wave = *reference;
    wave.pcm = NULL;
    wave.streamed = 1;
    AudioVariant variant = {.weight = 1, .layer_count = 1,
        .layers = {{.wave = 0, .volume = 0.7f, .pitch_min = 0.65f, .pitch_max = 1.45f, .loop = 1}}};
    AudioCue cue = {.variant_count = 1, .variants = &variant};
    AudioBank bank = {.wave_count = 1, .cue_count = 1, .waves = &wave, .cues = &cue};
    AudioWave pcm_wave = *reference;
    AudioBank pcm_bank = bank;
    pcm_bank.waves = &pcm_wave;
    AudioMixer actual, expected;
    audio_init(&actual, &bank);
    audio_init(&expected, &pcm_bank);
    audio_play(&actual, 0, 0.8f);
    audio_play(&expected, 0, 0.8f);
    mix_equal(&actual, &expected, 1);
    assert(streamed_voices(&actual) == 1);
    const uint32_t loop_frames = (uint32_t)((double)reference->frames * AUDIO_RATE / reference->rate / 0.65 * 3) + 2048;
    for (uint32_t frame = 0; frame < loop_frames; frame += 509) mix_equal(&actual, &expected, 509);
    audio_cue_volume(&actual, 0, 0.25f);
    audio_cue_volume(&expected, 0, 0.25f);
    mix_equal(&actual, &expected, 4093);
    audio_play(&actual, 0, 0.6f);
    audio_play(&expected, 0, 0.6f);
    mix_equal(&actual, &expected, 7);
    assert(streamed_voices(&actual) == 2);
    audio_stop_cue(&actual, 0);
    audio_stop_cue(&expected, 0);
    mix_equal(&actual, &expected, 1024);
    assert(streamed_voices(&actual) == 0);
    for (int voice = 0; voice < AUDIO_VOICES + 5; voice++) {
        audio_play(&actual, 0, 0.2f);
        audio_play(&expected, 0, 0.2f);
    }
    mix_equal(&actual, &expected, 2048);
    assert(streamed_voices(&actual) == AUDIO_VOICES);
    audio_stop_sfx(&actual);
    audio_stop_sfx(&expected);
    mix_equal(&actual, &expected, 1024);
    assert(streamed_voices(&actual) == 0);
    audio_play(&actual, 0, 1);
    audio_play(&expected, 0, 1);
    mix_equal(&actual, &expected, 0);
    audio_shutdown(&actual);
    audio_shutdown(&actual);
    audio_shutdown(&expected);
    assert(streamed_voices(&actual) == 0);
    wave.size = 0;
    audio_play(&actual, 0, 1);
    audio_mix(&actual, NULL, 0);
    assert(streamed_voices(&actual) == 0);
    audio_shutdown(&actual);
}

static int ogg_channels(const AudioWave *wave) {
    if (wave->pcm) return wave->channels;
    int error = 0;
    stb_vorbis *vorbis = stb_vorbis_open_memory(wave->ogg, (int)wave->size, &error, NULL);
    if (!vorbis) return 0;
    const int channels = stb_vorbis_get_info(vorbis).channels;
    stb_vorbis_close(vorbis);
    return channels;
}

static void dialogue_parity(const AudioBank *bank) {
    AudioBank reference = *bank;
    reference.waves = calloc(bank->wave_count + 1, sizeof(*reference.waves));
    assert(reference.waves);
    memcpy(reference.waves, bank->waves, bank->wave_count * sizeof(*reference.waves));
    unsigned streamed_cues = 0;
    for (uint32_t cue = 0; cue < bank->cue_count; cue++) {
        uint32_t output_frames = 0;
        int streamed = 0;
        for (uint32_t variant = 0; variant < bank->cues[cue].variant_count; variant++) {
            const AudioVariant *source = &bank->cues[cue].variants[variant];
            for (uint32_t layer = 0; layer < source->layer_count; layer++)
                streamed |= bank->waves[source->layers[layer].wave].streamed;
        }
        if (!streamed) continue;
        streamed_cues++;
        for (uint32_t variant = 0; variant < bank->cues[cue].variant_count; variant++) {
            const AudioVariant *source = &bank->cues[cue].variants[variant];
            for (uint32_t layer = 0; layer < source->layer_count; layer++) {
                assert(!bank->waves[source->layers[layer].wave].pcm);
                AudioWave *wave = &reference.waves[source->layers[layer].wave];
                if (!wave->pcm) {
                    const int frames = stb_vorbis_decode_memory(wave->ogg, (int)wave->size,
                                                               &wave->channels, &wave->rate, &wave->pcm);
                    assert(frames > 0);
                    wave->frames = (uint32_t)frames;
                }
                const uint32_t frames = (uint32_t)((double)wave->frames * AUDIO_RATE / wave->rate /
                                                    source->layers[layer].pitch_min) + 2048;
                if (frames > output_frames) output_frames = frames;
            }
        }
        AudioMixer actual, expected;
        audio_init(&actual, bank);
        audio_init(&expected, &reference);
        audio_play(&actual, cue, 0.8f);
        audio_play(&expected, cue, 0.8f);
        mix_equal(&actual, &expected, 0);
        assert(streamed_voices(&actual) > 0);
        for (uint32_t frame = 0; frame < output_frames; frame += 1024) mix_equal(&actual, &expected, 1024);
        assert(streamed_voices(&actual) == 0);
        audio_shutdown(&actual);
        audio_shutdown(&expected);
    }
    assert(streamed_cues == 55);  /* 46 + the technical announcer voices sysv_na_4..12 */
    printf("streamed speech: %u cues match full PCM through EOF\n", streamed_cues);
    for (int channels = 1; channels <= 2; channels++) {
        AudioWave *shortest = NULL;
        for (uint32_t wave = 0; wave < bank->wave_count; wave++) {
            AudioWave *candidate = &reference.waves[wave];
            if (candidate->ogg && ogg_channels(candidate) == channels &&
                (!shortest || candidate->size < shortest->size)) shortest = candidate;
        }
        assert(shortest);
        if (!shortest->pcm) {
            const int frames = stb_vorbis_decode_memory(shortest->ogg, (int)shortest->size,
                                                       &shortest->channels, &shortest->rate, &shortest->pcm);
            assert(frames > 0);
            shortest->frames = (uint32_t)frames;
        }
        stream_controls(shortest);
    }
    for (uint32_t wave = 0; wave < bank->wave_count; wave++)
        if (reference.waves[wave].pcm != bank->waves[wave].pcm) free(reference.waves[wave].pcm);
    free(reference.waves);
}

typedef struct {
    AudioBank bank;
    int result;
} Preparation;

static void *prepare_audio(void *argument) {
    Preparation *pending = argument;
    char error[256];
    pending->result = audio_prepare(&pending->bank, error, sizeof(error));
    return NULL;
}

static void prepare_while_mixing(AudioBank *bank, AudioMixer *mixer, AudioMixer *reference) {
    Preparation pending = {*bank, -1};
    const size_t bytes = (bank->wave_count + 1) * sizeof(*bank->waves);
    pending.bank.waves = malloc(bytes);
    assert(pending.bank.waves);
    memcpy(pending.bank.waves, bank->waves, bytes);
    pthread_t worker;
    assert(pthread_create(&worker, NULL, prepare_audio, &pending) == 0);
    for (int chunk = 0; chunk < 64; chunk++) {
        int16_t actual[2048], expected[2048];
        audio_mix(mixer, actual, 1024);
        audio_mix(reference, expected, 1024);
        assert(!memcmp(actual, expected, sizeof(actual)));
    }
    assert(pthread_join(worker, NULL) == 0);
    assert(pending.result == 0 && pending.bank.prepared);
    memcpy(bank->waves, pending.bank.waves, bytes);
    bank->prepared = pending.bank.prepared;
    free(pending.bank.waves);
}

/* Retro BGM: each main music has its "_8bit" arrangement; the switch picks it at start and restarts playing music. */
static void eight_bit_music(const AudioBank *bank) {
    static const char *const names[] = {"bgm1", "menu", "opening", "intro", "boss_appear", "boss", "result",
                                        "boss_defeat"};
    for (unsigned k = 0; k < sizeof(names) / sizeof(*names); k++) {
        char variant[40];
        snprintf(variant, sizeof(variant), "%s_8bit", names[k]);
        const int music = audio_find_music(bank, names[k]), eight = audio_find_music(bank, variant);
        assert(music >= 0 && eight >= 0 && bank->music[music].eight_bit == eight && bank->music[eight].eight_bit < 0);
    }
    const int bgm1 = audio_find_music(bank, "bgm1"), bgm1_8bit = audio_find_music(bank, "bgm1_8bit");
    static AudioMixer a, b;
    static int16_t out_a[4096 * 2], out_b[4096 * 2];
    audio_music_eight_bit_default(1);
    audio_init(&a, bank);
    audio_music_eight_bit_default(0);
    audio_init(&b, bank);
    assert(a.eight_bit && !b.eight_bit);
    audio_play_music(&a, bgm1);
    audio_play_music(&b, bgm1_8bit);
    for (int block = 0; block < 32; block++) {
        audio_mix(&a, out_a, 4096);
        audio_mix(&b, out_b, 4096);
        assert(!memcmp(out_a, out_b, sizeof(out_a)));
    }
    audio_music_eight_bit_sync(&a, 0);  /* restarts bgm1 in its original arrangement */
    audio_play_music(&b, bgm1);
    for (int block = 0; block < 8; block++) {
        audio_mix(&a, out_a, 4096);
        audio_mix(&b, out_b, 4096);
        assert(!memcmp(out_a, out_b, sizeof(out_a)));
    }
    assert(!a.eight_bit && a.music_playing == bgm1);
    audio_music_eight_bit_sync(&a, 0);
    assert(a.head == a.tail);  /* no command once the switch matches */
    audio_shutdown(&a);
    audio_shutdown(&b);
}

static void localized_speech(const AudioBank *bank) {
    unsigned checked = 0;
    for (int language = 1; language <= 2; language++) {
        if (!(audio_language_mask(bank) & (1u << language))) continue;
        AudioBank reference = *bank;
        reference.waves = calloc(bank->wave_count, sizeof(*reference.waves));
        assert(reference.waves);
        for (uint32_t wave = 0; wave < bank->wave_count; wave++) {
            reference.waves[wave] = *audio_language_wave(&bank->waves[wave], language);
            memset(reference.waves[wave].localized, 0, sizeof(reference.waves[wave].localized));
        }
        int selected = -1;
        for (uint32_t cue = 0; cue < bank->cue_count && selected < 0; cue++)
            for (uint32_t variant = 0; variant < bank->cues[cue].variant_count && selected < 0; variant++)
                for (uint32_t layer = 0; layer < bank->cues[cue].variants[variant].layer_count; layer++) {
                    const int wave = bank->cues[cue].variants[variant].layers[layer].wave;
                    if (bank->waves[wave].localized[language - 1]) { selected = (int)cue; break; }
                }
        assert(selected >= 0);
        AudioMixer actual, expected;
        audio_init(&actual, bank);
        audio_init(&expected, &reference);
        audio_language_set(language);
        audio_play(&actual, selected, 1);
        audio_language_set(0);
        audio_play(&expected, selected, 1);
        for (int block = 0; block < 100; block++) mix_equal(&actual, &expected, 1024);
        assert(actual.head == actual.tail);
        audio_shutdown(&actual);
        audio_shutdown(&expected);
        free(reference.waves);
        checked++;
    }
    printf("localized speech: %u languages match selected-wave playback after a queued language change\n", checked);
}

/* SoundNodeConcatenator music (the staff roll): a chained track waits silently, then starts in the very chunk the
   track before it ends, at its own gain. */
static void chained_music(const AudioBank *source) {
    int32_t wave = -1;
    for (uint32_t music = 0; music < source->music_count; music++)
        for (uint32_t track = 0; track < source->music[music].track_count; track++) {
            const int32_t candidate = source->music[music].tracks[track].wave;
            if (wave < 0 || source->waves[candidate].duration < source->waves[wave].duration) wave = candidate;
        }
    assert(wave >= 0 && source->waves[wave].duration < 20);
    AudioMusic music[2] = {{"single", 1, {{wave, 0, 0, 0, -1, 0}}, -1},
                           {"chained", 2, {{wave, 0, 0, 0, -1, 0},
                                           {wave, AUDIO_TRACK_CHAINED | 40u << AUDIO_TRACK_GAIN_SHIFT, 0, 0, -1, 0}}, -1}};
    AudioBank bank = *source;
    bank.music = music;
    bank.music_count = 2;
    static AudioMixer single, chained;
    audio_init(&single, &bank);
    audio_init(&chained, &bank);
    audio_play_music(&single, 0);
    audio_play_music(&chained, 1);
    enum { CHUNK = 256 };
    int16_t a[CHUNK * 2], b[CHUNK * 2];
    unsigned frames = 0;
    double first = 0, second = 0;
    audio_mix(&single, a, 0);
    audio_mix(&chained, b, 0);
    assert(chained.streams[0].active && chained.streams[1].waiting && !chained.streams[1].active);
    while (single.streams[0].active) {
        audio_mix(&single, a, CHUNK);
        audio_mix(&chained, b, CHUNK);
        if (single.streams[0].active) assert(!memcmp(a, b, sizeof(a)) && chained.streams[1].waiting);
        for (int sample = 0; sample < CHUNK * 2; sample++) first += (double)a[sample] * a[sample];
        frames += CHUNK;
        assert(frames < (unsigned)(AUDIO_RATE * 25));
    }
    assert(!chained.streams[0].active && chained.streams[1].active && !chained.streams[1].waiting);
    while (chained.streams[1].active) {
        audio_mix(&chained, b, CHUNK);
        for (int sample = 0; sample < CHUNK * 2; sample++) second += (double)b[sample] * b[sample];
    }
    const double ratio = sqrt(second / first);
    assert(ratio > .35 && ratio < .45);
    printf("chained music: second track after %.2fs at %.2f of its level\n", (double)frames / AUDIO_RATE, ratio);
    audio_shutdown(&single);
    audio_shutdown(&chained);
}

int main(int argc, char **argv) {
    assert(argc == 3);
    AudioBank menu = {0}, full = {0};
    char error[256];
    clock_t started = clock();
    assert(audio_load_menu(&menu, argv[2], error, sizeof(error)) == 0);
    const double menu_seconds = (double)(clock() - started) / CLOCKS_PER_SEC;
    started = clock();
    assert(audio_load(&full, argv[1], error, sizeof(error)) == 0);
    const double full_seconds = (double)(clock() - started) / CLOCKS_PER_SEC;
    assert(!menu.prepared && full.prepared);
    localized_speech(&full);
    dialogue_parity(&full);
    eight_bit_music(&full);
    chained_music(&full);
    assert(menu.cue_count == full.cue_count && menu.wave_count == full.wave_count);
    AudioMixer music_probe;
    audio_init(&music_probe, &menu);
    const int menu_music = audio_find_music(&menu, "menu");
    assert(menu_music >= 0);
    audio_play_music(&music_probe, menu_music);
    int first_audible = -1;
    for (int frame = 0; frame < AUDIO_RATE * 8; frame += 1024) {
        int16_t output[2048];
        audio_mix(&music_probe, output, 1024);
        for (int sample = 0; sample < 2048 && first_audible < 0; sample++)
            if (abs(output[sample]) > 32) first_audible = frame + sample / 2;
    }
    assert(first_audible >= 0 && first_audible < AUDIO_RATE / 10);
    printf("menu music first audible: %.3fs\n", (double)first_audible / AUDIO_RATE);
    audio_shutdown(&music_probe);
    unsigned char *expected = calloc(menu.wave_count, 1);
    int16_t **original = calloc(menu.wave_count, sizeof(*original));
    assert(expected && original);
    const char *names[] = {"sys_cursor", "sys_select", "sys_cancel", "title_ambient", "title_voice"};
    AudioMixer menu_mixer, full_mixer;
    audio_init(&menu_mixer, &menu);
    audio_init(&full_mixer, &full);
    for (unsigned name = 0; name < sizeof(names) / sizeof(*names); name++) {
        const int cue = audio_find_cue(&menu, names[name]);
        assert(cue >= 0 && cue == audio_find_cue(&full, names[name]));
        for (uint32_t variant = 0; variant < menu.cues[cue].variant_count; variant++) {
            const AudioVariant *source = &menu.cues[cue].variants[variant];
            for (uint32_t layer = 0; layer < source->layer_count; layer++) {
                const uint32_t wave = (uint32_t)source->layers[layer].wave;
                expected[wave] = !menu.waves[wave].streamed;
            }
        }
        audio_play(&menu_mixer, cue, 1);
        audio_play(&full_mixer, cue, 1);
        int16_t menu_output[2048], full_output[2048];
        audio_mix(&menu_mixer, menu_output, 1024);
        audio_mix(&full_mixer, full_output, 1024);
        assert(!memcmp(menu_output, full_output, sizeof(menu_output)));
    }
    audio_play_music(&menu_mixer, audio_find_music(&menu, "menu"));
    audio_play_music(&full_mixer, audio_find_music(&full, "menu"));
    for (int chunk = 0; chunk < 8; chunk++) {
        int16_t menu_output[2048], full_output[2048];
        audio_mix(&menu_mixer, menu_output, 1024);
        audio_mix(&full_mixer, full_output, 1024);
        assert(!memcmp(menu_output, full_output, sizeof(menu_output)));
    }
    unsigned menu_waves = 0, full_waves = 0;
    size_t menu_bytes = 0, full_bytes = 0;
    for (uint32_t wave = 0; wave < menu.wave_count; wave++) {
        assert(!!menu.waves[wave].pcm == expected[wave]);
        original[wave] = menu.waves[wave].pcm;
        if (original[wave]) {
            menu_waves++;
            menu_bytes += (size_t)menu.waves[wave].frames * menu.waves[wave].channels * sizeof(int16_t);
        }
        if (full.waves[wave].pcm) {
            full_waves++;
            full_bytes += (size_t)full.waves[wave].frames * full.waves[wave].channels * sizeof(int16_t);
        }
    }
    assert(menu_waves > 0 && menu_waves < full_waves && menu_bytes < full_bytes);
    size_t packed_size = 0;
    uint8_t *packed = file_read_all(argv[2], &packed_size);
    assert(packed && packed_size > 48);
    char corrupt_path[] = "/tmp/mn9-audio-bank-XXXXXX";
    const int corrupt_fd = mkstemp(corrupt_path);
    assert(corrupt_fd >= 0);
    FILE *corrupt = fdopen(corrupt_fd, "wb");
    assert(corrupt);
    assert(fwrite(packed, 1, packed_size - 2, corrupt) == packed_size - 2);
    assert(fclose(corrupt) == 0);
    AudioBank invalid = {0};
    assert(audio_load(&invalid, corrupt_path, error, sizeof(error)) != 0 && !invalid.blob);
    const uint32_t invalid_channels = 3;
    memcpy(packed + 40, &invalid_channels, sizeof(invalid_channels));
    corrupt = fopen(corrupt_path, "wb");
    assert(corrupt && fwrite(packed, 1, packed_size, corrupt) == packed_size);
    assert(fclose(corrupt) == 0);
    assert(audio_load(&invalid, corrupt_path, error, sizeof(error)) != 0 && !invalid.blob);
    audio_free(&invalid);
    assert(remove(corrupt_path) == 0);
    free(packed);
    started = clock();
    prepare_while_mixing(&menu, &menu_mixer, &full_mixer);
    printf("bundled preparation with mixing: %.3fs CPU\n", (double)(clock() - started) / CLOCKS_PER_SEC);
    assert(audio_prepare(&menu, error, sizeof(error)) == 0);
    assert(menu.music_count == full.music_count && menu.notify_count == full.notify_count);
    assert(!memcmp(menu.music, full.music, menu.music_count * sizeof(*menu.music)));
    assert(!memcmp(menu.notifies, full.notifies, menu.notify_count * sizeof(*menu.notifies)));
    for (uint32_t cue = 0; cue < menu.cue_count; cue++) {
        assert(!strcmp(menu.cues[cue].name, full.cues[cue].name));
        assert(menu.cues[cue].variant_count == full.cues[cue].variant_count);
        assert(!memcmp(menu.cues[cue].variants, full.cues[cue].variants,
                       menu.cues[cue].variant_count * sizeof(AudioVariant)));
    }
    for (uint32_t wave = 0; wave < menu.wave_count; wave++) {
        const AudioWave *actual = &menu.waves[wave], *reference = &full.waves[wave];
        if (original[wave]) assert(actual->pcm == original[wave]);
        assert(!!actual->pcm == !!reference->pcm);
        assert(actual->frames == reference->frames && actual->channels == reference->channels && actual->rate == reference->rate);
        if (actual->pcm) {
            assert(actual->pcm == actual->stored_pcm && !actual->ogg && !actual->size);
            assert(!memcmp(actual->pcm, reference->pcm, (size_t)actual->frames * actual->channels * sizeof(int16_t)));
        } else {
            assert(!actual->stored_pcm && actual->ogg && actual->size == reference->size);
            assert(!memcmp(actual->ogg, reference->ogg, actual->size));
        }
    }
            int16_t continued_menu[2048], continued_full[2048];
            audio_mix(&menu_mixer, continued_menu, 1024);
            audio_mix(&full_mixer, continued_full, 1024);
            assert(!memcmp(continued_menu, continued_full, sizeof(continued_menu)));
            audio_shutdown(&menu_mixer);
            audio_shutdown(&full_mixer);
    printf("menu: %u waves, %zu PCM bytes, %.3fs CPU; full: %u waves, %zu PCM bytes, %.3fs CPU\n",
           menu_waves, menu_bytes, menu_seconds, full_waves, full_bytes, full_seconds);
    free(expected);
    free(original);
    audio_free(&menu);
    assert(audio_load_menu(&menu, argv[1], error, sizeof(error)) == 0);
    int deferred = -1;
    for (uint32_t wave = 0; wave < menu.wave_count; wave++)
        if (!menu.waves[wave].pcm && full.waves[wave].pcm) {
            deferred = (int)wave;
            break;
        }
    assert(deferred >= 0);
    if (menu.waves[deferred].ogg) {  // packed banks store effects as PCM, which cannot fail to decode
        const uint32_t valid_size = menu.waves[deferred].size;
        menu.waves[deferred].size = 0;
        assert(audio_prepare(&menu, error, sizeof(error)) != 0 && !menu.prepared);
        menu.waves[deferred].size = valid_size;
    }
    audio_init(&menu_mixer, &menu);
    audio_init(&full_mixer, &full);
    audio_play_music(&menu_mixer, audio_find_music(&menu, "menu"));
    audio_play_music(&full_mixer, audio_find_music(&full, "menu"));
    prepare_while_mixing(&menu, &menu_mixer, &full_mixer);
    audio_shutdown(&menu_mixer);
    audio_shutdown(&full_mixer);
    audio_free(&menu);
    audio_free(&full);
    audio_free(&menu);
    assert(!menu.blob && !menu.prepared);
    assert(audio_load_menu(&menu, "/missing/audio.bin", error, sizeof(error)) != 0);
    audio_free(&menu);
    return 0;
}