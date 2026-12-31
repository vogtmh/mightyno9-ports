#include "audio.h"
#include <math.h>

#include "file_io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_VORBIS_HEADER_ONLY
#include "third_party/stb_vorbis.c"

enum { CMD_CUE, CMD_MUSIC, CMD_STOP_SFX, CMD_MUSIC_GAIN, CMD_STOP_CUE, CMD_CUE_VOLUME, CMD_BANK_CUE, CMD_SKIN_CUE,
       CMD_EIGHT_BIT, CMD_MUSIC_FROM };
#define MUSIC_VOLUME 0.7f
#define QUEUE_SIZE 64
#define MIX_CHUNK 1024

typedef struct {
    const uint8_t *p, *end;
    int ok;
} Cursor;

static const void *take(Cursor *c, size_t n) {
    if (!c->ok || (size_t)(c->end - c->p) < n) {
        c->ok = 0;
        return NULL;
    }
    const void *r = c->p;
    c->p += n;
    return r;
}

static uint32_t u32(Cursor *c) {
    uint32_t v = 0;
    const void *p = take(c, 4);
    if (p) memcpy(&v, p, 4);
    return v;
}

static int audio_menu_cue(const char *name) {
    static const char *const names[] = {"sys_cursor", "sys_select", "sys_cancel", "title_ambient", "title_voice"};
    for (unsigned index = 0; index < sizeof(names) / sizeof(*names); index++)
        if (!strcmp(name, names[index])) return 1;
    return 0;
}

static int audio_speech_cue(const char *name) {
    return !strncmp(name, "me01_", 5) || !strncmp(name, "ne01_", 5) || !strncmp(name, "sysv_", 5) ||
           !strncmp(name, "voice_", 6) || !strncmp(name, "ray_explain_", 12) || !strcmp(name, "title_voice") ||
           !strcmp(name, "boss_finish_voice");
}

static void audio_mark_streamed(AudioBank *bank) {
    for (int speech = 1; speech >= 0; speech--)
        for (uint32_t cue = 0; cue < bank->cue_count; cue++) {
            if (audio_speech_cue(bank->cues[cue].name) != speech) continue;
            for (uint32_t variant = 0; variant < bank->cues[cue].variant_count; variant++) {
                const AudioVariant *source = &bank->cues[cue].variants[variant];
                for (uint32_t layer = 0; layer < source->layer_count; layer++)
                    bank->waves[source->layers[layer].wave].streamed = speech;
            }
        }
}

static int audio_decode_waves(AudioBank *bank, int menu_only, char *error, size_t error_size) {
    for (uint32_t cue = 0; cue < bank->cue_count; cue++) {
        if (menu_only && !audio_menu_cue(bank->cues[cue].name)) continue;
        for (uint32_t variant = 0; variant < bank->cues[cue].variant_count; variant++) {
            const AudioVariant *source = &bank->cues[cue].variants[variant];
            for (uint32_t layer = 0; layer < source->layer_count; layer++) {
                AudioWave *wave = &bank->waves[source->layers[layer].wave];
                if (wave->pcm || wave->streamed) continue;
                if (wave->stored_pcm) {
                    wave->pcm = (int16_t *)wave->stored_pcm;
                    continue;
                }
                short *pcm = NULL;
                const int frames = stb_vorbis_decode_memory(wave->ogg, (int)wave->size, &wave->channels, &wave->rate, &pcm);
                if (frames <= 0 || !pcm || wave->channels < 1 || wave->channels > 2) {
                    free(pcm);
                    snprintf(error, error_size, "cannot decode sound %u", (unsigned)cue);
                    return -1;
                }
                wave->pcm = pcm;
                wave->frames = (uint32_t)frames;
            }
        }
    }
    bank->prepared = !menu_only;
    return 0;
}

static int audio_decode_cues(AudioBank *bank, int menu_only, char *error, size_t error_size) {
    const int outer = load_profile_enter(LOAD_SOUND);
    const int result = audio_decode_waves(bank, menu_only, error, error_size);
    load_profile_leave(outer);
    return result;
}

int audio_prepare(AudioBank *bank, char *error, size_t error_size) {
    return bank->prepared ? 0 : audio_decode_cues(bank, 0, error, error_size);
}

static int audio_load_bank(AudioBank *bank, const char *path, int menu_only, char *error, size_t error_size) {
    memset(bank, 0, sizeof(*bank));
    size_t size = 0;
    bank->blob = file_read_all(path, &size);
    if (!bank->blob) {
        snprintf(error, error_size, "cannot read %s", path);
        return -1;
    }
    const int read_ok = 1;
    Cursor c = {bank->blob, bank->blob + (read_ok ? size : 0), read_ok};
    const void *magic = take(&c, 4);
    if (!magic || memcmp(magic, "MN9A", 4) != 0) goto corrupt;
    const uint32_t version = u32(&c);
    if (version < 1 || version > 4) goto corrupt;
    const int packed = version == 2 || version == 4;
    bank->wave_count = u32(&c);
    bank->cue_count = u32(&c);
    bank->music_count = u32(&c);
    bank->notify_count = u32(&c);
    if (!c.ok || bank->wave_count > 4096 || bank->cue_count > 4096 || bank->music_count > 256 || bank->notify_count > 65536)
        goto corrupt;
    bank->waves = calloc(bank->wave_count + 1, sizeof(AudioWave));
    bank->cues = calloc(bank->cue_count + 1, sizeof(AudioCue));
    bank->music = calloc(bank->music_count + 1, sizeof(AudioMusic));
    bank->notifies = calloc(bank->notify_count + 1, sizeof(AudioNotify));
    if (!bank->waves || !bank->cues || !bank->music || !bank->notifies) goto corrupt;
    for (uint32_t i = 0; i < bank->wave_count; i++) {
        AudioWave *w = &bank->waves[i];
        const uint32_t encoding = packed ? u32(&c) : 0;
        w->size = u32(&c);
        const void *d = take(&c, 4);
        if (d) memcpy(&w->duration, d, 4);
        const uint32_t frames = packed ? u32(&c) : 0;
        const uint32_t channels = packed ? u32(&c) : 0;
        const uint32_t rate = packed ? u32(&c) : 0;
        const void *payload = take(&c, w->size);
        take(&c, (4 - w->size % 4) % 4);
        if (!c.ok) goto corrupt;
        if (encoding == 1) {
            if (!frames || channels < 1 || channels > 2 || !rate || rate > 384000 ||
                (uint64_t)frames * channels * sizeof(int16_t) != w->size) goto corrupt;
            w->stored_pcm = payload;
            w->frames = frames;
            w->channels = (int)channels;
            w->rate = (int)rate;
            w->size = 0;
        } else if (!encoding && !frames && !channels && !rate && w->size) w->ogg = payload;
        else goto corrupt;
    }
    for (uint32_t i = 0; i < bank->cue_count; i++) {
        AudioCue *q = &bank->cues[i];
        const void *name = take(&c, 32);
        if (!name) goto corrupt;
        memcpy(q->name, name, 32);
        q->name[31] = 0;
        q->variant_count = u32(&c);
        if (!c.ok || q->variant_count > 64 || !(q->variants = calloc(q->variant_count + 1, sizeof(AudioVariant)))) goto corrupt;
        for (uint32_t v = 0; v < q->variant_count; v++) {
            AudioVariant *var = &q->variants[v];
            const void *wt = take(&c, 4);
            if (wt) memcpy(&var->weight, wt, 4);
            var->layer_count = u32(&c);
            if (!c.ok || var->layer_count > AUDIO_MAX_LAYERS) goto corrupt;
            for (uint32_t l = 0; l < var->layer_count; l++) {
                const void *layer = take(&c, sizeof(AudioLayer));
                if (!layer) goto corrupt;
                memcpy(&var->layers[l], layer, sizeof(AudioLayer));
                if (var->layers[l].wave < 0 || (uint32_t)var->layers[l].wave >= bank->wave_count) goto corrupt;
            }
        }
    }
    for (uint32_t i = 0; i < bank->music_count; i++) {
        AudioMusic *mu = &bank->music[i];
        const void *name = take(&c, 32);
        if (!name) goto corrupt;
        memcpy(mu->name, name, 32);
        mu->name[31] = 0;
        mu->track_count = u32(&c);
        if (!c.ok || mu->track_count > AUDIO_MAX_TRACKS) goto corrupt;
        for (uint32_t t = 0; t < mu->track_count; t++) {
            const void *tr = take(&c, sizeof(AudioTrack));
            if (!tr) goto corrupt;
            memcpy(&mu->tracks[t], tr, sizeof(AudioTrack));
            if (mu->tracks[t].wave < 0 || (uint32_t)mu->tracks[t].wave >= bank->wave_count ||
                !bank->waves[mu->tracks[t].wave].ogg) goto corrupt;
        }
    }
    for (uint32_t i = 0; i < bank->music_count; i++) {
        char variant[40];
        snprintf(variant, sizeof(variant), "%s_8bit", bank->music[i].name);
        bank->music[i].eight_bit = -1;
        for (uint32_t k = 0; k < bank->music_count; k++)
            if (!strcmp(bank->music[k].name, variant)) bank->music[i].eight_bit = (int32_t)k;
    }
    for (uint32_t i = 0; i < bank->notify_count; i++) {
        const void *n = take(&c, sizeof(AudioNotify));
        if (!n) goto corrupt;
        memcpy(&bank->notifies[i], n, sizeof(AudioNotify));
        bank->notifies[i].clip[31] = 0;
        if (bank->notifies[i].cue < 0 || (uint32_t)bank->notifies[i].cue >= bank->cue_count) goto corrupt;
    }
    if (version >= 3) {
        bank->localized_count = u32(&c);
        if (!c.ok || bank->localized_count > bank->wave_count * 2) goto corrupt;
        bank->localized = calloc(bank->localized_count + 1, sizeof(AudioWave));
        if (!bank->localized) goto corrupt;
        for (uint32_t index = 0; index < bank->localized_count; index++) {
            const uint32_t base = u32(&c), language = u32(&c);
            if (!c.ok || base >= bank->wave_count || language < 1 || language > 2 ||
                bank->waves[base].localized[language - 1]) goto corrupt;
            AudioWave *wave = &bank->localized[index];
            wave->size = u32(&c);
            const void *duration = take(&c, 4);
            if (duration) memcpy(&wave->duration, duration, 4);
            wave->ogg = take(&c, wave->size);
            take(&c, (4 - wave->size % 4) % 4);
            if (!c.ok || wave->size < 4 || memcmp(wave->ogg, "OggS", 4) ||
                !isfinite(wave->duration) || wave->duration <= 0) goto corrupt;
            wave->streamed = 1;
            bank->waves[base].localized[language - 1] = wave;
        }
    }
    if (!c.ok || c.p != c.end) goto corrupt;
    audio_mark_streamed(bank);
    if (packed)
        for (uint32_t cue = 0; cue < bank->cue_count; cue++)
            for (uint32_t variant = 0; variant < bank->cues[cue].variant_count; variant++) {
                const AudioVariant *source = &bank->cues[cue].variants[variant];
                for (uint32_t layer = 0; layer < source->layer_count; layer++) {
                    const AudioWave *wave = &bank->waves[source->layers[layer].wave];
                    if (wave->streamed ? !wave->ogg : !wave->stored_pcm) goto corrupt;
                }
            }
    if (audio_decode_cues(bank, menu_only, error, error_size)) {
        audio_free(bank);
        return -1;
    }
    return 0;
corrupt:
    snprintf(error, error_size, "%s is not a valid audio file; re-run tools/export_audio.py", path);
    audio_free(bank);
    return -1;
}

int audio_load(AudioBank *bank, const char *path, char *error, size_t error_size) {
    return audio_load_bank(bank, path, 0, error, error_size);
}

int audio_load_menu(AudioBank *bank, const char *path, char *error, size_t error_size) {
    return audio_load_bank(bank, path, 1, error, error_size);
}

void audio_free(AudioBank *bank) {
    for (uint32_t i = 0; bank->waves && i < bank->wave_count; i++)
        if (bank->waves[i].pcm != bank->waves[i].stored_pcm) free(bank->waves[i].pcm);
    for (uint32_t i = 0; bank->cues && i < bank->cue_count; i++) free(bank->cues[i].variants);
    free(bank->waves);
    free(bank->localized);
    free(bank->cues);
    free(bank->music);
    free(bank->notifies);
    free(bank->blob);
    memset(bank, 0, sizeof(*bank));
}

int audio_find_cue(const AudioBank *bank, const char *name) {
    for (uint32_t i = 0; i < bank->cue_count; i++)
        if (!strcmp(bank->cues[i].name, name)) return (int)i;
    return -1;
}

int audio_find_music(const AudioBank *bank, const char *name) {
    for (uint32_t i = 0; i < bank->music_count; i++)
        if (!strcmp(bank->music[i].name, name)) return (int)i;
    return -1;
}

static int g_eight_bit_default;
static int g_audio_language;

void audio_language_set(int language) { g_audio_language = language >= 0 && language <= 2 ? language : 0; }
int audio_language_get(void) { return g_audio_language; }

const AudioWave *audio_language_wave(const AudioWave *wave, int language) {
    return language >= 1 && language <= 2 && wave->localized[language - 1] ? wave->localized[language - 1] : wave;
}

unsigned audio_language_mask(const AudioBank *bank) {
    unsigned mask = 1;
    if (bank) for (uint32_t index = 0; index < bank->wave_count; index++)
        for (int language = 0; language < 2; language++)
            if (bank->waves[index].localized[language]) mask |= 2u << language;
    return mask;
}

void audio_music_eight_bit_default(int on) { g_eight_bit_default = !!on; }

void audio_init(AudioMixer *m, const AudioBank *bank) {
    memset(m, 0, sizeof(*m));
    m->bank = bank;
    m->eight_bit = g_eight_bit_default;
    m->music_playing = -1;
    m->sfx_volume = 1.0f;
    m->music_volume = MUSIC_VOLUME;
    m->rng = 0x9e3779b9u;
}

static void push_bank(AudioMixer *m, int type, int index, float volume, const AudioBank *bank, float pan) {
    const uint32_t head = m->head;
    if (head - m->tail >= QUEUE_SIZE) return;
    m->queue[head % QUEUE_SIZE] = (AudioCommand){type, index, volume, bank, g_audio_language, pan};
    __sync_synchronize();
    m->head = head + 1;
}

static void push(AudioMixer *m, int type, int index, float volume) { push_bank(m, type, index, volume, NULL, 0); }

static int pop(AudioMixer *m, AudioCommand *cmd) {
    if (m->tail == m->head) return 0;
    __sync_synchronize();
    *cmd = m->queue[m->tail % QUEUE_SIZE];
    m->tail++;
    return 1;
}

void audio_play(AudioMixer *m, int cue, float volume) {
    if (cue >= AUDIO_SKIN_CUE) push(m, CMD_SKIN_CUE, cue - AUDIO_SKIN_CUE, volume);
    else if (m->bank && cue >= 0 && (uint32_t)cue < m->bank->cue_count) push(m, CMD_CUE, cue, volume);
}

void audio_play_bank_cue(AudioMixer *m, int cue, float volume) {
    audio_play_bank_cue_panned(m, cue, volume, 0);
}

void audio_play_bank_cue_panned(AudioMixer *m, int cue, float volume, float pan) {
    if (cue >= 0) push_bank(m, CMD_BANK_CUE, cue, volume, NULL, fminf(1, fmaxf(-1, pan)));
}

void audio_play_music(AudioMixer *m, int music) { push(m, CMD_MUSIC, music, 1.0f); }
void audio_play_music_from(AudioMixer *m, const AudioBank *bank, int music) {
    push_bank(m, CMD_MUSIC_FROM, music, 1.0f, bank, 0);
}
void audio_music_eight_bit(AudioMixer *m, int on) { push(m, CMD_EIGHT_BIT, !!on, 0.0f); }
void audio_stop_sfx(AudioMixer *m) { push(m, CMD_STOP_SFX, 0, 0.0f); }
void audio_music_gain(AudioMixer *m, float gain) { push(m, CMD_MUSIC_GAIN, 0, gain); }

void audio_stop_cue(AudioMixer *m, int cue) {
    if (m->bank && cue >= 0) push(m, CMD_STOP_CUE, cue, 0.0f);
}

void audio_cue_volume(AudioMixer *m, int cue, float volume) {
    if (m->bank && cue >= 0) push(m, CMD_CUE_VOLUME, cue, volume);
}

static float frand(AudioMixer *m) {
    m->rng = m->rng * 1664525u + 1013904223u;
    return (float)(m->rng >> 8) * (1.0f / 16777216.0f);
}

typedef struct AudioVoiceStream {
    stb_vorbis *decoder;
    uint32_t first, count;
    int16_t buffer[2050];
    int16_t first_frame[2];
} AudioVoiceStream;

static void stop_voice(AudioVoice *voice) {
    if (voice->stream) {
        stb_vorbis_close(voice->stream->decoder);
        free(voice->stream);
    }
    memset(voice, 0, sizeof(*voice));
}

static int voice_stream_frame(AudioVoiceStream *stream, int channels, uint32_t index, int16_t out[2]) {
    if (!index && stream->count) {
        memcpy(out, stream->first_frame, sizeof(stream->first_frame));
        return 1;
    }
    if (index < stream->first) {
        if (!stb_vorbis_seek_start(stream->decoder)) return 0;
        stream->first = stream->count = 0;
    }
    while (index >= stream->first + stream->count) {
        const uint32_t retained = stream->count ? 1 : 0;
        if (retained) {
            memcpy(stream->buffer, stream->buffer + (stream->count - 1) * channels,
                   (size_t)channels * sizeof(int16_t));
            stream->first += stream->count - 1;
        }
        const int decoded = stb_vorbis_get_samples_short_interleaved(stream->decoder, channels,
                                                                    stream->buffer + retained * channels, 2048);
        if (decoded <= 0) return 0;
        stream->count = retained + (uint32_t)decoded;
        if (!stream->first) {
            stream->first_frame[0] = stream->buffer[0];
            stream->first_frame[1] = stream->buffer[channels == 2 ? 1 : 0];
        }
    }
    const int16_t *samples = stream->buffer + (index - stream->first) * channels;
    out[0] = samples[0];
    out[1] = samples[channels == 2 ? 1 : 0];
    return 1;
}

static void set_voice_volume(AudioVoice *voice, float volume) {
    voice->multiplier = volume;
    const float gain = voice->base * volume * 65536.0f;
    voice->gain[0] = (int32_t)(gain * (1 - fmaxf(0, voice->pan)));
    voice->gain[1] = (int32_t)(gain * (1 + fminf(0, voice->pan)));
}

/* id: what audio_stop_cue / audio_cue_volume match. A zero layer mask selects a variant normally. */
static void start_cue(AudioMixer *m, const AudioBank *bank, int cue, int id, float volume, float pan,
                      int language, uint32_t variant, uint32_t layers) {
    const AudioCue *q = &bank->cues[cue];
    if (!q->variant_count) return;
    if (!layers) {
        float total = 0;
        for (uint32_t v = 0; v < q->variant_count; v++) total += q->variants[v].weight;
        float pick = frand(m) * total;
        variant = q->variant_count - 1;
        for (uint32_t v = 0; v < q->variant_count; v++) {
            if (pick < q->variants[v].weight) {
                variant = v;
                break;
            }
            pick -= q->variants[v].weight;
        }
        layers = (1u << AUDIO_MAX_LAYERS) - 1;
    }
    if (variant >= q->variant_count) return;
    const AudioVariant *var = &q->variants[variant];
    for (uint32_t l = 0; l < var->layer_count; l++) {
        if (!(layers & (1u << l))) continue;
        const AudioLayer *layer = &var->layers[l];
        const AudioWave *w = audio_language_wave(&bank->waves[layer->wave], language);
        if (!w->pcm && !w->streamed) continue;
        AudioVoiceStream *stream = NULL;
        int channels = w->channels, rate = w->rate;
        uint32_t frames = w->frames;
        if (!w->pcm) {
            int error = 0;
            stream = calloc(1, sizeof(*stream));
            if (!stream) continue;
            stream->decoder = stb_vorbis_open_memory(w->ogg, (int)w->size, &error, NULL);
            if (!stream->decoder) {
                free(stream);
                continue;
            }
            const stb_vorbis_info info = stb_vorbis_get_info(stream->decoder);
            channels = info.channels;
            rate = (int)info.sample_rate;
            frames = stb_vorbis_stream_length_in_samples(stream->decoder);
            if (channels < 1 || channels > 2 || rate <= 0 || !frames) {
                stb_vorbis_close(stream->decoder);
                free(stream);
                continue;
            }
        }
        AudioVoice *voice = &m->voices[0];
        for (int k = 0; k < AUDIO_VOICES; k++) {
            if (!m->voices[k].pcm && !m->voices[k].stream) {
                voice = &m->voices[k];
                break;
            }
            if (m->voices[k].pos > voice->pos) voice = &m->voices[k];  /* steal the one furthest along */
        }
        const float pitch = layer->pitch_min + (layer->pitch_max - layer->pitch_min) * frand(m);
        stop_voice(voice);
        voice->pcm = w->pcm;
        voice->stream = stream;
        voice->frames = frames;
        voice->channels = channels;
        voice->loop = (int)layer->loop;
        voice->pos = 0;
        voice->step = (uint64_t)((double)rate * pitch / AUDIO_RATE * 4294967296.0);
        voice->cue = id;
        voice->variant = variant;
        voice->layer = l;
        voice->base = layer->volume * m->sfx_volume;
        voice->pan = pan;
        set_voice_volume(voice, volume);
    }
}

static void stop_sfx(AudioMixer *m) {
    for (int k = 0; k < AUDIO_VOICES; k++) stop_voice(&m->voices[k]);
}

static int music_active(const AudioMixer *m) {
    for (int t = 0; t < AUDIO_MAX_TRACKS; t++)
        if (m->streams[t].active || m->streams[t].waiting) return 1;
    return 0;
}

static void stop_music(AudioMixer *m) {
    for (int t = 0; t < AUDIO_MAX_TRACKS; t++) {
        if (m->streams[t].vorbis) stb_vorbis_close((stb_vorbis *)m->streams[t].vorbis);
        memset(&m->streams[t], 0, sizeof(m->streams[t]));
    }
}

void audio_music_bank(AudioMixer *m, const AudioBank *bank) {
    stop_music(m);
    m->music_bank = bank;
    m->music_playing = -1;
}

void audio_cue_bank(AudioMixer *m, const AudioBank *bank) {
    for (int k = 0; k < AUDIO_VOICES; k++)
        if (m->voices[k].cue >= AUDIO_BANK_CUE && m->voices[k].cue < AUDIO_SKIN_CUE) stop_voice(&m->voices[k]);
    m->cue_bank = bank;
}

void audio_skin_bank(AudioMixer *m, const AudioBank *bank) {
    for (int k = 0; k < AUDIO_VOICES; k++)
        if (m->voices[k].cue >= AUDIO_SKIN_CUE) stop_voice(&m->voices[k]);
    m->skin_bank = bank;
    m->skin_bank_generation++;  /* the same AudioBank address may be reused for another skin */
}

static void start_music(AudioMixer *m, int music) {
    stop_music(m);
    m->music_time = 0;
    const AudioBank *bank = m->music_bank ? m->music_bank : m->bank;
    m->music_playing = music;
    if (!bank || music < 0 || (uint32_t)music >= bank->music_count) return;
    if (m->eight_bit && bank->music[music].eight_bit >= 0) music = bank->music[music].eight_bit;
    const AudioMusic *mu = &bank->music[music];
    for (uint32_t t = 0; t < mu->track_count; t++) {
        const AudioWave *w = &bank->waves[mu->tracks[t].wave];
        int err = 0;
        stb_vorbis *v = stb_vorbis_open_memory(w->ogg, (int)w->size, &err, NULL);
        if (!v) continue;
        const stb_vorbis_info info = stb_vorbis_get_info(v);
        AudioStream *s = &m->streams[t];
        s->vorbis = v;
        s->track = &mu->tracks[t];
        s->loop = !!(mu->tracks[t].loop & AUDIO_TRACK_LOOP);
        s->waiting = t > 0 && (mu->tracks[t].loop & AUDIO_TRACK_CHAINED);
        s->active = !s->waiting;
        s->step = (uint32_t)((double)info.sample_rate / AUDIO_RATE * 65536.0);
        s->frac = 0x10000;  /* pull the first two frames before mixing */
    }
}

static void stream_frame(AudioStream *s, int16_t out[2]) {
    if (s->read >= s->buffered) {
        s->buffered = stb_vorbis_get_samples_short_interleaved((stb_vorbis *)s->vorbis, 2, s->buffer, 2048);
        if (s->buffered <= 0 && s->loop) {
            stb_vorbis_seek_start((stb_vorbis *)s->vorbis);
            s->buffered = stb_vorbis_get_samples_short_interleaved((stb_vorbis *)s->vorbis, 2, s->buffer, 2048);
        }
        s->read = 0;
        if (s->buffered <= 0) {
            s->active = 0;
            out[0] = out[1] = 0;
            return;
        }
    }
    out[0] = s->buffer[s->read * 2];
    out[1] = s->buffer[s->read * 2 + 1];
    s->read++;
}

static float track_gain(const AudioTrack *t, double time) {
    const uint32_t percent = (t->loop >> AUDIO_TRACK_GAIN_SHIFT) & 0xff;
    float g = percent ? (float)percent / 100.0f : 1.0f;
    if (t->fade_in_delay > 0.0f || t->fade_in > 0.0f) {
        const float x = (float)(time - t->fade_in_delay) / (t->fade_in > 0.001f ? t->fade_in : 0.001f);
        g *= x < 0 ? 0 : x > 1 ? 1 : x;
    }
    if (t->fade_out_delay >= 0.0f) {
        const float x = (float)(time - t->fade_out_delay) / (t->fade_out > 0.001f ? t->fade_out : 0.001f);
        g *= x < 0 ? 1 : x > 1 ? 0 : 1 - x;
    }
    return g;
}

static void mix_chunk(AudioMixer *m, int16_t *out, int frames) {
    static int32_t acc[MIX_CHUNK * 2];
    memset(acc, 0, (size_t)frames * 2 * sizeof(int32_t));
    for (int k = 0; k < AUDIO_VOICES; k++) {
        AudioVoice *v = &m->voices[k];
        if (!v->pcm && !v->stream) continue;
        const int32_t gain[2] = {v->gain[0], v->gain[1]};
        for (int i = 0; i < frames; i++) {
            uint32_t idx = (uint32_t)(v->pos >> 32);
            if (idx >= v->frames) {
                if (!v->loop) {
                    stop_voice(v);
                    break;
                }
                v->pos -= (uint64_t)v->frames << 32;
                idx = (uint32_t)(v->pos >> 32);
            }
            const uint32_t nxt = idx + 1 < v->frames ? idx + 1 : (v->loop ? 0 : idx);
            const int32_t frac = (int32_t)((v->pos >> 16) & 0xffff);
            int16_t current[2], next[2];
            if (v->stream && (!voice_stream_frame(v->stream, v->channels, idx, current) ||
                              !voice_stream_frame(v->stream, v->channels, nxt, next))) {
                stop_voice(v);
                break;
            }
            for (int ch = 0; ch < 2; ch++) {
                const int sc = v->channels == 2 ? ch : 0;
                const int32_t a = v->stream ? current[ch] : v->pcm[idx * v->channels + sc];
                const int32_t b = v->stream ? next[ch] : v->pcm[nxt * v->channels + sc];
                const int32_t s = a + (int32_t)(((int64_t)(b - a) * frac) >> 16);
                acc[i * 2 + ch] += (int32_t)(((int64_t)s * gain[ch]) >> 16);
            }
            v->pos += v->step;
        }
    }
    int from[AUDIO_MAX_TRACKS] = {0};
    for (int t = 0; t < AUDIO_MAX_TRACKS; t++) {
        AudioStream *s = &m->streams[t];
        if (!s->active) continue;
        const double t0 = m->music_time, t1 = t0 + (double)frames / AUDIO_RATE;
        const float g0 = track_gain(s->track, t0) * m->music_volume, g1 = track_gain(s->track, t1) * m->music_volume;
        if (s->track->fade_out_delay >= 0.0f && t0 > s->track->fade_out_delay + s->track->fade_out) {
            s->active = 0;
            continue;
        }
        for (int i = from[t]; i < frames && s->active; i++) {
            while (s->frac >= 0x10000) {
                s->prev[0] = s->next[0];
                s->prev[1] = s->next[1];
                stream_frame(s, s->next);
                s->frac -= 0x10000;
            }
            if (!s->active) {
                if (t + 1 < AUDIO_MAX_TRACKS && m->streams[t + 1].waiting) {
                    m->streams[t + 1].waiting = 0;
                    m->streams[t + 1].active = 1;
                    from[t + 1] = i;
                }
                break;
            }
            const int32_t gain = (int32_t)((g0 + (g1 - g0) * (float)i / (float)frames) * 65536.0f);
            for (int ch = 0; ch < 2; ch++) {
                const int32_t smp = s->prev[ch] + (((s->next[ch] - s->prev[ch]) * (int32_t)s->frac) >> 16);
                acc[i * 2 + ch] += (int32_t)(((int64_t)smp * gain) >> 16);
            }
            s->frac += s->step;
        }
    }
    m->music_time += (double)frames / AUDIO_RATE;
    for (int i = 0; i < frames * 2; i++) out[i] = (int16_t)(acc[i] > 32767 ? 32767 : acc[i] < -32768 ? -32768 : acc[i]);
}

static void process_commands(AudioMixer *m) {
    AudioCommand cmd;
    while (pop(m, &cmd)) {
        if (!m->bank) continue;
        if (cmd.type == CMD_CUE) start_cue(m, m->bank, cmd.index, cmd.index, cmd.volume, 0, cmd.language, 0, 0);
        else if (cmd.type == CMD_BANK_CUE) {
            if (m->cue_bank && (uint32_t)cmd.index < m->cue_bank->cue_count)
                start_cue(m, m->cue_bank, cmd.index, AUDIO_BANK_CUE + cmd.index, cmd.volume, cmd.pan, cmd.language, 0, 0);
        }
        else if (cmd.type == CMD_SKIN_CUE) {
            if (m->skin_bank && (uint32_t)cmd.index < m->skin_bank->cue_count)
                start_cue(m, m->skin_bank, cmd.index, AUDIO_SKIN_CUE + cmd.index, cmd.volume, 0, cmd.language, 0, 0);
        }
        else if (cmd.type == CMD_MUSIC) start_music(m, cmd.index);
        else if (cmd.type == CMD_MUSIC_FROM) {
            m->music_bank = cmd.bank;
            start_music(m, cmd.index);
        }
        else if (cmd.type == CMD_EIGHT_BIT) {
            const int changed = m->eight_bit != cmd.index;
            m->eight_bit = cmd.index;
            if (changed && music_active(m)) start_music(m, m->music_playing);  /* the other arrangement, from its start */
        }
        else if (cmd.type == CMD_MUSIC_GAIN) m->music_volume = MUSIC_VOLUME * cmd.volume;
        else if (cmd.type == CMD_STOP_CUE || cmd.type == CMD_CUE_VOLUME) {
            for (int k = 0; k < AUDIO_VOICES; k++) {
                AudioVoice *v = &m->voices[k];
                if ((!v->pcm && !v->stream) || v->cue != cmd.index) continue;
                if (cmd.type == CMD_STOP_CUE) stop_voice(v);
                else set_voice_volume(v, cmd.volume);
            }
        }
        else if (cmd.type == CMD_STOP_SFX) stop_sfx(m);
    }
}

void audio_checkpoint_capture(AudioMixer *m, AudioCheckpoint *checkpoint) {
    process_commands(m);
    *checkpoint = (AudioCheckpoint){
        .music_bank = m->music_bank, .cue_bank = m->cue_bank, .music = m->music_playing,
        .music_gain = m->music_volume, .skin_bank_generation = m->skin_bank_generation,
    };
    for (int k = 0; k < AUDIO_VOICES; k++) {
        const AudioVoice *v = &m->voices[k];
        if (!v->loop || (!v->pcm && !v->stream)) continue;
        int i = 0;
        while (i < checkpoint->loop_count && checkpoint->loops[i].cue != v->cue) i++;
        if (i == checkpoint->loop_count) {
            checkpoint->loops[i].cue = v->cue;
            checkpoint->loops[i].volume = v->multiplier;
            checkpoint->loops[i].pan = v->pan;
            checkpoint->loops[i].variant = v->variant;
            checkpoint->loop_count++;
        }
        if (checkpoint->loops[i].variant == v->variant) checkpoint->loops[i].layers |= 1u << v->layer;
    }
}

void audio_checkpoint_restore(AudioMixer *m, const AudioCheckpoint *checkpoint) {
    /* Discard stale gameplay commands, but honor a user setting not yet seen by the mixer. */
    int eight_bit = m->eight_bit;
    AudioCommand cmd;
    while (pop(m, &cmd))
        if (cmd.type == CMD_EIGHT_BIT) eight_bit = cmd.index;
    stop_sfx(m);

    const AudioBank *old_bank = m->music_bank ? m->music_bank : m->bank;
    const AudioBank *new_bank = checkpoint->music_bank ? checkpoint->music_bank : m->bank;
    const int music = checkpoint->music;
    const int arrangement_changed = eight_bit != m->eight_bit && new_bank && music >= 0 &&
        (uint32_t)music < new_bank->music_count && new_bank->music[music].eight_bit >= 0 && music_active(m);
    m->music_bank = checkpoint->music_bank;
    m->music_volume = checkpoint->music_gain;
    m->eight_bit = eight_bit;
    if (music != m->music_playing || (music >= 0 && old_bank != new_bank) || arrangement_changed)
        start_music(m, music);

    for (int i = 0; i < checkpoint->loop_count; i++) {
        const int id = checkpoint->loops[i].cue;
        int cue = id;
        const AudioBank *bank = m->bank;
        if (id >= AUDIO_SKIN_CUE) {
            if (checkpoint->skin_bank_generation != m->skin_bank_generation) continue;
            bank = m->skin_bank;
            cue -= AUDIO_SKIN_CUE;
        } else if (id >= AUDIO_BANK_CUE) {
            if (checkpoint->cue_bank != m->cue_bank) continue;
            bank = m->cue_bank;
            cue -= AUDIO_BANK_CUE;
        }
        if (bank && (uint32_t)cue < bank->cue_count)
            start_cue(m, bank, cue, id, checkpoint->loops[i].volume, checkpoint->loops[i].pan,
                      g_audio_language, checkpoint->loops[i].variant, checkpoint->loops[i].layers);
    }
}

void audio_mix(AudioMixer *m, int16_t *out, int frames) {
    process_commands(m);
    while (frames > 0) {
        const int n = frames < MIX_CHUNK ? frames : MIX_CHUNK;
        mix_chunk(m, out, n);
        out += n * 2;
        frames -= n;
    }
}

void audio_shutdown(AudioMixer *m) {
    stop_music(m);
    stop_sfx(m);
}
