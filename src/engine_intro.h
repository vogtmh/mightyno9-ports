#ifndef MN9_ENGINE_INTRO_H
#define MN9_ENGINE_INTRO_H
/* The engine intro between the loading screen and the title: MPEG-1 video and MP2 sound (tools/encode-engine-intro.sh)
   decoded by pl_mpeg. The sound is decoded up front, the pictures one by one as they are shown. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define PLM_NO_STDIO
#include "third_party/pl_mpeg.h"

#define ENGINE_INTRO_RATE 48000

typedef struct {
    plm_t *plm;
    int width, height;
    double fps;
    int shown;      /* index of the picture last decoded, -1 before the first */
    int ended;      /* no pictures left */
    int16_t *pcm;   /* stereo; the caller may take it over and set it to NULL */
    unsigned pcm_frames;
} EngineIntro;

static inline void engine_intro_close(EngineIntro *v) {
    if (v->plm) plm_destroy(v->plm);
    free(v->pcm);
    memset(v, 0, sizeof(*v));
}

/* data (malloc) belongs to the intro from here on, also on failure. */
static inline int engine_intro_open(EngineIntro *v, uint8_t *data, size_t size) {
    memset(v, 0, sizeof(*v));
    v->shown = -1;
    if (!data || !size) {
        free(data);
        return -1;
    }
    v->plm = plm_create_with_memory(data, size, 1);
    if (!v->plm || !plm_has_headers(v->plm) || !plm_get_num_video_streams(v->plm)) goto fail;
    v->width = plm_get_width(v->plm);
    v->height = plm_get_height(v->plm);
    v->fps = plm_get_framerate(v->plm);
    if (v->width <= 0 || v->height <= 0 || v->fps <= 0.0) goto fail;
    if (plm_get_num_audio_streams(v->plm) && plm_get_samplerate(v->plm) == ENGINE_INTRO_RATE) {
        unsigned capacity = 0;
        plm_samples_t *s;
        plm_set_video_enabled(v->plm, 0);
        while ((s = plm_decode_audio(v->plm))) {
            if (v->pcm_frames + s->count > capacity) {
                capacity = capacity ? capacity * 2 : ENGINE_INTRO_RATE * 8;
                int16_t *grown = realloc(v->pcm, (size_t)capacity * 2 * sizeof(*grown));
                if (!grown) goto fail;
                v->pcm = grown;
            }
            for (unsigned i = 0; i < s->count * 2; i++) {
                const float x = s->interleaved[i] * 32767.0f;
                v->pcm[v->pcm_frames * 2 + i] = (int16_t)(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x);
            }
            v->pcm_frames += s->count;
        }
        plm_rewind(v->plm);
        plm_set_video_enabled(v->plm, 1);
    }
    plm_set_audio_enabled(v->plm, 0);
    return 0;
fail:
    engine_intro_close(v);
    return -1;
}

/* The picture due at time seconds. The offset keeps displays refreshing at one or two times the picture rate clear
   of the rounding boundary, where jitter would repeat and drop pictures. */
static inline int engine_intro_due(double time, double fps) {
    return time < 0.0 ? 0 : (int)floor(time * fps + 0.75);
}

/* Writes the picture due at time into rgba (stride bytes a row, alpha left alone); 1 if it changed. */
static inline int engine_intro_step(EngineIntro *v, double time, uint8_t *rgba, int stride) {
    const int due = engine_intro_due(time, v->fps);
    plm_frame_t *frame = NULL;
    while (!v->ended && v->shown < due) {
        plm_frame_t *next = plm_decode_video(v->plm);
        if (next) frame = next, v->shown++;
        else v->ended = 1;
    }
    if (!frame) return 0;
    plm_frame_to_rgba(frame, rgba, stride);
    return 1;
}
#endif
