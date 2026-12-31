#ifndef MN9_AUDIO_H
#define MN9_AUDIO_H
/* Sound cues and music from audio.bin (tools/export_audio.py), mixed in software to 48 kHz stereo.
   The game thread queues commands; the platform audio thread/callback calls audio_mix. */
#include <stddef.h>
#include <stdint.h>

#define AUDIO_RATE 48000
#define AUDIO_VOICES 24
#define AUDIO_MAX_LAYERS 4
#define AUDIO_MAX_TRACKS 4

typedef struct AudioWave {
    const uint8_t *ogg;
    uint32_t size;
    float duration;
    int16_t *pcm;       /* prepared before playback for effects; speech/music stream from ogg */
    uint32_t frames;
    int channels, rate;
    int streamed;
    const int16_t *stored_pcm;
    struct AudioWave *localized[2];
} AudioWave;

typedef struct {
    int32_t wave;
    float volume, pitch_min, pitch_max;
    uint32_t loop;
} AudioLayer;

typedef struct {
    float weight;
    uint32_t layer_count;
    AudioLayer layers[AUDIO_MAX_LAYERS];
} AudioVariant;

typedef struct {
    char name[32];
    uint32_t variant_count;
    AudioVariant *variants;
} AudioCue;

/* AudioTrack.loop flags: loops; starts the frame the previous track ends (a SoundNodeConcatenator); bits 8-15 volume
   percent (0 = 100). */
enum { AUDIO_TRACK_LOOP = 1, AUDIO_TRACK_CHAINED = 2, AUDIO_TRACK_GAIN_SHIFT = 8 };
typedef struct {
    int32_t wave;
    uint32_t loop;
    float fade_in_delay, fade_in, fade_out_delay, fade_out;  /* fade_out_delay < 0: never fades out */
} AudioTrack;

typedef struct {
    char name[32];
    uint32_t track_count;
    AudioTrack tracks[AUDIO_MAX_TRACKS];
    int32_t eight_bit;  /* the "<name>_8bit" arrangement (Retro BGM), or -1; found at load */
} AudioMusic;

typedef struct {
    char clip[32];
    float time;
    int32_t cue;
} AudioNotify;

typedef struct {
    uint32_t wave_count, cue_count, music_count, notify_count;
    AudioWave *waves;
    AudioCue *cues;
    AudioMusic *music;
    AudioNotify *notifies;
    uint8_t *blob;
    int prepared;
    AudioWave *localized;
    uint32_t localized_count;
} AudioBank;

typedef struct {
    const int16_t *pcm;
    struct AudioVoiceStream *stream;
    uint32_t frames;
    int channels, loop;
    uint64_t pos, step;  /* 32.32 fixed point frames */
    int32_t gain[2];     /* 16.16 left/right gains */
    float pan;           /* -1 left, 0 centered, +1 right */
    int cue;             /* the cue that started it */
    float base;          /* layer volume * sfx volume, before the per-play multiplier */
    float multiplier;
    uint32_t variant, layer;
} AudioVoice;

typedef struct {
    void *vorbis;
    int channels, loop, active;
    int waiting;  /* AUDIO_TRACK_CHAINED: opened, starts when the previous stream ends */
    const AudioTrack *track;
    int16_t buffer[2048];
    int buffered, read;
    uint32_t frac, step;  /* 16.16 source frames per output frame */
    int16_t prev[2], next[2];
} AudioStream;

typedef struct {
    int type, index;
    float volume;
    const AudioBank *bank;
    int language;
    float pan;
} AudioCommand;

typedef struct {
    const AudioBank *bank;
    const AudioBank *music_bank;  /* NULL: music comes from bank */
    const AudioBank *cue_bank;    /* audio_play_bank_cue's bank (a stage package's voices), or NULL */
    const AudioBank *skin_bank;   /* cues played as AUDIO_SKIN_CUE + index (Beck's Retro Hero sounds), or NULL */
    int eight_bit;                /* Retro BGM: music plays its 8-bit arrangement where the bank has one */
    int music_playing;            /* the music last started (in the music bank), or -1 */
    AudioVoice voices[AUDIO_VOICES];
    AudioStream streams[AUDIO_MAX_TRACKS];
    double music_time;
    float sfx_volume, music_volume;
    uint32_t rng;
    AudioCommand queue[64];
    volatile uint32_t head, tail;
    uint32_t skin_bank_generation;
} AudioMixer;

typedef struct {
    const AudioBank *music_bank;  /* NULL: the mixer's own bank */
    const AudioBank *cue_bank;
    int music;
    float music_gain;            /* applied gain, including the nominal music volume */
    uint32_t skin_bank_generation;
    int loop_count;
    struct {
        int cue;
        float volume;            /* per-play multiplier, not the mixer SFX volume */
        float pan;
        uint32_t variant, layers;
    } loops[AUDIO_VOICES];
} AudioCheckpoint;

int audio_load(AudioBank *bank, const char *path, char *error, size_t error_size);
int audio_load_menu(AudioBank *bank, const char *path, char *error, size_t error_size);
int audio_prepare(AudioBank *bank, char *error, size_t error_size);
void audio_free(AudioBank *bank);
int audio_find_cue(const AudioBank *bank, const char *name);
int audio_find_music(const AudioBank *bank, const char *name);
void audio_language_set(int language);
int audio_language_get(void);
unsigned audio_language_mask(const AudioBank *bank);
const AudioWave *audio_language_wave(const AudioWave *wave, int language);

void audio_init(AudioMixer *m, const AudioBank *bank);
/* Game thread: queue a cue (volume multiplier) or switch the music (-1 stops it). */
void audio_play(AudioMixer *m, int cue, float volume);
void audio_play_music(AudioMixer *m, int music);
/* audio_play_music with later music indices taken from bank, switched on the mixer thread (no audio lock needed). */
void audio_play_music_from(AudioMixer *m, const AudioBank *bank, int music);
/* Retro BGM on/off; music already playing restarts in the other arrangement. */
void audio_music_eight_bit(AudioMixer *m, int on);
/* The switch audio_init gives new mixers. */
void audio_music_eight_bit_default(int on);
/* Per frame: sends the switch to a mixer with a bank that does not have it yet (new or re-initialised); waits for an
   empty queue, so a mixer nobody mixes yet never fills up with it. */
static inline void audio_music_eight_bit_sync(AudioMixer *m, int on) {
    if (m->bank && m->eight_bit != !!on && m->head == m->tail) audio_music_eight_bit(m, on);
}
/* With the platform audio lock held (mixing stopped): stop the music and take later music indices from bank
   (NULL = the mixer's own bank), so a stage package can bring its music without joining the main bank. */
void audio_music_bank(AudioMixer *m, const AudioBank *bank);
/* With the platform audio lock held: stop the voices of the old cue bank and play audio_play_bank_cue's cues from
   bank (NULL = none). Their voices answer audio_stop_cue(AUDIO_BANK_CUE + cue). */
#define AUDIO_BANK_CUE 0x100000
void audio_cue_bank(AudioMixer *m, const AudioBank *bank);
void audio_play_bank_cue(AudioMixer *m, int cue, float volume);
/* Like audio_play_bank_cue; attenuates the far channel for pan in [-1, 1]. */
void audio_play_bank_cue_panned(AudioMixer *m, int cue, float volume, float pan);
/* With the platform audio lock held: stop the old skin bank's voices; audio_play(AUDIO_SKIN_CUE + cue) then plays
   bank's cue (NULL = none, such ids stay silent). */
#define AUDIO_SKIN_CUE 0x200000
void audio_skin_bank(AudioMixer *m, const AudioBank *bank);
void audio_stop_sfx(AudioMixer *m);
/* Every voice of one cue: stop it, or set its per-play volume multiplier (distance attenuation). */
void audio_stop_cue(AudioMixer *m, int cue);
void audio_cue_volume(AudioMixer *m, int cue, float volume);
/* Music volume relative to the default (1 = normal), e.g. for fades. */
void audio_music_gain(AudioMixer *m, float gain);
/* Game thread with g_audio_mutex held (mixing stopped). Only valid on the same mixer and resident stage/banks.
   Capture drains queued commands. Restore drops pending gameplay commands and stops all SFX immediately.
   The same music keeps playing; changed music and captured loops start from the beginning with current settings.
   Only live, explicitly looping SFX layers are saved; game-retriggered one-shots aren't reconstructed.
   Loop phase and pitch aren't saved. For overlapping plays of one cue, the first live loop's variant and volume win.
   Loops from a replaced stage cue or skin bank are skipped. */
void audio_checkpoint_capture(AudioMixer *m, AudioCheckpoint *checkpoint);
void audio_checkpoint_restore(AudioMixer *m, const AudioCheckpoint *checkpoint);
/* Audio thread: interleaved stereo 16-bit output. */
void audio_mix(AudioMixer *m, int16_t *out, int frames);
void audio_shutdown(AudioMixer *m);

#endif
