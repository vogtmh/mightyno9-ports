/* Retro Hero DLC assets: the model swaps in for beck.bin (same skeleton, clips, sockets; crisp pixel textures; no
   finisher hands) and its sound bank replaces Beck's standard-form cues through the mixer's skin bank. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "beck_sfx.h"

static int64_t energy(AudioMixer *m) {
    static int16_t out[4800 * 2];
    int64_t sum = 0;
    for (int block = 0; block < 10; block++) {
        audio_mix(m, out, 4800);
        for (int i = 0; i < 4800 * 2; i++) sum += out[i] < 0 ? -out[i] : out[i];
    }
    return sum;
}

int main(int argc, char **argv) {
    assert(argc == 5);
    char error[256];
    Character beck, retro;
    assert(!character_load(&beck, argv[1], error, sizeof(error)));
    assert(!character_load(&retro, argv[2], error, sizeof(error)));
    assert(retro.bone_count == beck.bone_count && retro.clip_count == beck.clip_count);
    assert(!memcmp(retro.parents, beck.parents, beck.bone_count * sizeof(*beck.parents)));
    for (uint32_t c = 0; c < beck.clip_count; c++)
        assert(!strcmp(retro.clips[c].name, beck.clips[c].name) && retro.clips[c].frames == beck.clips[c].frames);
    assert(retro.socket_count == beck.socket_count);
    for (uint32_t s = 0; s < beck.socket_count; s++)
        assert(!strcmp(retro.sockets[s].name, beck.sockets[s].name) && retro.sockets[s].bone == beck.sockets[s].bone);
    const uint32_t looks = CHAR_BODY_NORMAL | CHAR_BODY_DASH | CHAR_BODY_SWOOP | CHAR_BODY_MIC | CHAR_BODY_MIC_TACKLE;
    assert((retro.body_flags & looks) == looks);
    assert(character_has_flag(&retro, CHAR_ARM_BUSTER) && !character_has_flag(&retro, CHAR_HAND_FINISH));
    assert(character_has_flag(&beck, CHAR_HAND_FINISH));
    int nearest = 0, standard_nearest = 0, unlit = 0;
    for (uint32_t s = 0; s < retro.section_count; s++) {
        const CharSection *cs = &retro.sections[s];
        if (!(cs->flags & (CHAR_BODY_NORMAL | CHAR_BODY_DASH | CHAR_ARM))) continue;
        assert(cs->diffuse >= 0 && (uint32_t)cs->diffuse < retro.texture_count);
        nearest += (retro.textures[cs->diffuse].flags & LEVEL_TEXTURE_NEAREST) != 0;
        unlit += cs->shade < 0;
    }
    for (uint32_t t = 0; t < beck.texture_count; t++) standard_nearest += beck.textures[t].flags & LEVEL_TEXTURE_NEAREST;
    assert(nearest > 0 && !standard_nearest && !unlit);

    AudioBank bank, skin;
    assert(!audio_load(&bank, argv[4], error, sizeof(error)));
    assert(!audio_load(&skin, argv[3], error, sizeof(error)));
    BeckSfx sfx;
    beck_sfx_init(&sfx, &bank, &skin);
    const int replaced[] = {sfx.foot, sfx.land, sfx.jump, sfx.dash_jump, sfx.shot, sfx.shot_power, sfx.dash[0],
                            sfx.dash[1], sfx.dash[2], sfx.death, sfx.climb};
    for (unsigned k = 0; k < sizeof(replaced) / sizeof(*replaced); k++) assert(replaced[k] >= AUDIO_SKIN_CUE);
    assert(sfx.hurt >= 0 && sfx.hurt < AUDIO_SKIN_CUE && sfx.stomp >= 0 && sfx.stomp < AUDIO_SKIN_CUE);
    assert(sfx.bank_foot == audio_find_cue(&bank, "foot"));
    BeckSfx plain;
    beck_sfx_init(&plain, &bank, NULL);
    assert(plain.jump == audio_find_cue(&bank, "jump") && plain.foot == plain.bank_foot);

    static AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_play(&mixer, sfx.jump, 1.0f);
    assert(energy(&mixer) == 0);  /* no skin bank: its cues stay silent */
    audio_skin_bank(&mixer, &skin);
    audio_play(&mixer, sfx.jump, 1.0f);
    assert(energy(&mixer) > 0);
    audio_play(&mixer, sfx.climb, 1.0f);
    audio_skin_bank(&mixer, NULL);  /* stops the skin bank's voices */
    assert(energy(&mixer) == 0);
    assert(plain.transform >= 0 && plain.transform_water >= 0 && plain.transform != plain.transform_water);
    assert(sfx.transform == plain.transform && sfx.transform_water == plain.transform_water);
    for (int retro_skin = 0; retro_skin < 2; retro_skin++) {
        audio_skin_bank(&mixer, retro_skin ? &skin : NULL);
        BeckSfx *feedback = retro_skin ? &sfx : &plain;
        for (int water = 0; water < 2; water++) {
            Player player = {0};
            player.to.clip = -1;
            player.in_water = water;
            player.event_count = 2;
            player.events[0].type = PEV_WEAPON_CHANGE;
            player.events[1].type = PEV_TRANSFORM;
            player.events[1].shot = 0;
            const unsigned before = mixer.head;
            beck_sfx_update(feedback, &mixer, &bank, &player, &beck, 1.0f / 60.0f);
            assert(mixer.head == before + 1);
            assert(mixer.queue[before % 64].index == (water ? plain.transform_water : plain.transform));
            assert(energy(&mixer) > 0);
            player.event_count = 1;
            player.events[0].type = PEV_TRANSFORM;
            player.events[0].shot = 1;
            const unsigned after = mixer.head;
            beck_sfx_update(feedback, &mixer, &bank, &player, &beck, 1.0f / 60.0f);
            assert(mixer.head == after);
        }
    }
    audio_shutdown(&mixer);
    for (int retro_skin = 0; retro_skin < 2; retro_skin++) {
        for (int water = 0; water < 2; water++) {
            audio_init(&mixer, &bank);
            audio_skin_bank(&mixer, retro_skin ? &skin : NULL);
            beck_sfx_init(&sfx, &bank, retro_skin ? &skin : NULL);
            assert(sfx.mic_move[water] >= 0 && sfx.mic_top[water] >= 0 &&
                   sfx.mic_crash[water] >= 0 && sfx.mic_turn[water] >= 0);
            Player player = {0};
            player.to.clip = -1;
            player.character = PLAYER_BECK;
            player.weapon = PLAYER_WEAPON_MIC;
            player.health = PLAYER_MAX_HEALTH;
            player.in_water = water;
            player.attack.state = TACKLE_DRIVE;
            player.attack.time = 0.1f;
            beck_sfx_update(&sfx, &mixer, &bank, &player, &beck, 0.5f);
            assert(sfx.mic_playing == sfx.mic_move[water] && sfx.mic_volume == 1.0f);
            assert(energy(&mixer) > 0);
            unsigned before = mixer.head;
            beck_sfx_update(&sfx, &mixer, &bank, &player, &beck, 0.1f);
            assert(mixer.head == before);
            player.attack.time = PLAYER_TACKLE_TOP_SPEED_TIME;
            beck_sfx_update(&sfx, &mixer, &bank, &player, &beck, 0.1f);
            assert(mixer.head == before + 1 && mixer.queue[before % 64].index == sfx.mic_top[water]);
            assert(energy(&mixer) > 0);
            player.event_count = 1;
            player.events[0].type = PEV_MIC_SPIN;
            before = mixer.head;
            beck_sfx_update(&sfx, &mixer, &bank, &player, &beck, 0.1f);
            assert(mixer.head == before + 1 && mixer.queue[before % 64].index == sfx.mic_turn[water]);
            assert(energy(&mixer) > 0);
            player.event_count = 0;
            player.in_water = !water;
            beck_sfx_update(&sfx, &mixer, &bank, &player, &beck, 0.1f);
            assert(sfx.mic_playing == sfx.mic_move[!water]);
            assert(energy(&mixer) > 0);
            player.attack.state = TACKLE_BUMP;
            before = mixer.head;
            beck_sfx_update(&sfx, &mixer, &bank, &player, &beck, 0.2f);
            assert(sfx.mic_playing == -1 && sfx.mic_volume == 0.0f);
            assert(mixer.queue[(mixer.head - 1) % 64].index == sfx.mic_crash[!water]);
            assert(mixer.head == before + 2 && energy(&mixer) > 0);
            for (int reason = 0; reason < 3; reason++) {
                player.weapon = PLAYER_WEAPON_MIC;
                player.health = PLAYER_MAX_HEALTH;
                player.attack.state = TACKLE_DRIVE;
                beck_sfx_update(&sfx, &mixer, &bank, &player, &beck, 0.5f);
                assert(energy(&mixer) > 0 && sfx.mic_playing >= 0);
                if (reason == 0) player.attack.state = TACKLE_NONE;
                else if (reason == 1) player.weapon = PLAYER_WEAPON_BUSTER;
                else player.health = 0;
                beck_sfx_update(&sfx, &mixer, &bank, &player, &beck, 0.2f);
                assert(sfx.mic_playing == -1 && sfx.mic_volume == 0.0f);
                energy(&mixer);
                for (int voice = 0; voice < AUDIO_VOICES; voice++)
                    assert(!mixer.voices[voice].pcm || (mixer.voices[voice].cue != sfx.mic_move[0] &&
                                                       mixer.voices[voice].cue != sfx.mic_move[1]));
            }
            audio_shutdown(&mixer);
        }
    }
    audio_free(&skin);
    audio_free(&bank);
    character_free(&retro);
    character_free(&beck);
    puts("retro hero ok");
    return 0;
}
