#ifndef MN9_HUD_VITA_H
#define MN9_HUD_VITA_H
#include "file_io.h"
#include "health_bar.h"
#include "hud_layout.h"
#include "player.h"
/* Original CokMain artwork; native layout matched to the reference at 960x544.
   This is not the original Scaleform timeline or font renderer. */
typedef struct {
    float x, y, width, u0, u1, time;
    int tier;
} HudEnergyQuad;

typedef struct {
    vita2d_texture *frame,*score,*fill,*portrait,*back,*face_back,*face_frame,*divider,*digits;
    vita2d_texture *call_face, *ray_face;  /* CokMain facePlCall; CokRay facePlNo09 (Ray DLC only) */
    vita2d_texture *ray_fill, *ray_divider, *ray_energy;  /* CokRay gaugePlHp and gaugeEnergy (Ray DLC only) */
    int character;    /* PLAYER_*: whose portrait sits next to the gauge */
    int native_face;  /* src/form_tray.h draws this character's frameFace (portrait and ring) instead */
    float slide_y;    /* hud_slide_offset: the score window slides with the gauge */
    float score_shown, score_speed;  /* CokScore scoreNumCurrent / scoreNumMoveSpeed (per 60 fps frame) */
    unsigned score_target;           /* scoreNum */
    vita2d_texture *tier_fill[2], *ray_tier_fill[2];  /* the fills recoloured for boost / overcharge */
    vita2d_texture *tier_frame[2];                   /* and the tracks under them */
    HealthBarFx health_fx;
    vita2d_texture *alert, *back_alert;  /* frameHpBase 'alert': the glow under the tracks (I42), hp-back in red */
    void (*draw_energy)(void *user, const HudEnergyQuad *quad);
    void *energy_user;
} GameHud;

/* CokScore SetScore + UpdateScore: a higher score rolls up over scoreNumMoveTime (12 frames at 60 fps); a lower one (a
   new game, a load: InitScore) shows at once. Returns the score to draw. */
static inline unsigned hud_score_tick(GameHud *h, unsigned score, float dt) {
    if (score < h->score_target) {
        h->score_shown = (float)score, h->score_speed = 0.0f;
    } else if (score != h->score_target) {
        h->score_speed = ((float)score - h->score_shown) / 12.0f;
    }
    h->score_target = score;
    h->score_shown = fminf(h->score_shown + h->score_speed * dt * 60.0f, (float)score);
    return (unsigned)h->score_shown;
}

/* CokMainIn / CokMainOut: gaugePlFrameIn and CokScore frameIn move both from -256 stage pixels down to their rest over
   frames 2..16 at 60 fps (FrameOut mirrors it). frames = how far in: 0 (above the screen) .. HUD_SLIDE_FRAMES. */
#define HUD_SLIDE_FRAMES 14.0f
#define HUD_SLIDE_Y 128.0f
static inline float hud_slide(float frames, int shown, float dt) {
    return fminf(fmaxf(frames + (shown ? dt : -dt) * 60.0f, 0.0f), HUD_SLIDE_FRAMES);
}
static inline float hud_slide_offset(float frames) {
    return -HUD_SLIDE_Y * (1.0f - floorf(frames) / HUD_SLIDE_FRAMES);
}
static vita2d_texture *hud_png(const char *path) {
#ifdef __vita__
    if (data_pack_entry(path)) {
        size_t size;
        uint8_t *png = file_read_all(path, &size);
        vita2d_texture *t = png ? vita2d_load_PNG_buffer(png) : NULL;
        free(png);
        return t;
    }
#endif
    return vita2d_load_PNG_file(path);
}
static vita2d_texture *hud_texture(const char *name) {
    char path[160];
    snprintf(path,sizeof(path),"ux0:data/mn9vita/ui/%s.png",name);
    vita2d_texture *t=hud_png(path);
    if(!t){snprintf(path,sizeof(path),"app0:data/ui/%s.png",name);t=hud_png(path);}
    return t;
}
/* The fill's brightness carried onto a tier colour (port boost / overcharge), with its highlights kept white. */
static vita2d_texture *hud_tier_texture(const vita2d_texture *src, int r, int g, int b) {
    if (!src) return NULL;
    const unsigned w = vita2d_texture_get_width(src), h = vita2d_texture_get_height(src);
    vita2d_texture *t = vita2d_create_empty_texture(w, h);
    if (!t) return NULL;
    const unsigned char *in = vita2d_texture_get_datap(src);
    unsigned char *out = vita2d_texture_get_datap(t);
    const unsigned in_stride = vita2d_texture_get_stride(src), out_stride = vita2d_texture_get_stride(t);
    const int tint[3] = {r, g, b};
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++) {
            const unsigned char *s = in + y * in_stride + x * 4;
            unsigned char *d = out + y * out_stride + x * 4;
#ifdef HUD_PREMULTIPLIED
            const float mul = s[3] / 255.0f, unmul = s[3] ? 1.0f / mul : 0.0f;
#else
            const float unmul = 1.0f, mul = 1.0f;
#endif
            const float lum = (0.3f * s[0] + 0.59f * s[1] + 0.11f * s[2]) * unmul / 255.0f;
            const float k = 0.3f + 0.7f * lum, high = 160.0f * fmaxf(0.0f, lum - 0.75f);
            for (int c = 0; c < 3; c++) d[c] = (unsigned char)(fminf(255.0f, tint[c] * k + high) * mul);
            d[3] = s[3];
        }
    return t;
}
/* The silhouette in plain red: the alert's colour transform (multiply 0, add red) at its peak. */
static vita2d_texture *hud_red_texture(const vita2d_texture *src) {
    if (!src) return NULL;
    const unsigned w = vita2d_texture_get_width(src), h = vita2d_texture_get_height(src);
    vita2d_texture *t = vita2d_create_empty_texture(w, h);
    if (!t) return NULL;
    const unsigned char *in = vita2d_texture_get_datap(src);
    unsigned char *out = vita2d_texture_get_datap(t);
    const unsigned in_stride = vita2d_texture_get_stride(src), out_stride = vita2d_texture_get_stride(t);
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++) {
            const unsigned char *s = in + y * in_stride + x * 4;
            unsigned char *d = out + y * out_stride + x * 4;
#ifdef HUD_PREMULTIPLIED
            d[0] = s[3];
#else
            d[0] = 255;
#endif
            d[1] = d[2] = 0;
            d[3] = s[3];
        }
    return t;
}
/* A colour to modulate HUD textures with (premultiplied where the texels are). */
static inline unsigned hud_tint(float r, float g, float b, float a) {
#ifdef HUD_PREMULTIPLIED
    r *= a, g *= a, b *= a;
#endif
    return RGBA8((int)(255 * r), (int)(255 * g), (int)(255 * b), (int)(255 * a));
}
static void hud_trim_gauge_stem(vita2d_texture *back) {
    if (!back) return;
    if (vita2d_texture_get_width(back) != 256 || vita2d_texture_get_height(back) != 216) {
        fprintf(stderr, "HUD: hp-back must be 256x216 for gauge-stem cleanup\n");
        return;
    }
    unsigned char *pixels = vita2d_texture_get_datap(back);
    if (!pixels) {
        fprintf(stderr, "HUD: cannot access hp-back pixels for gauge-stem cleanup\n");
        return;
    }
    const unsigned stride = vita2d_texture_get_stride(back);
    /* Match the approved preview: restore only the stem's rectangle from the clean left circular arc. */
    for (unsigned y = 78; y < 144; y++)
        for (unsigned x = 168; x < 192; x++)
            memcpy(pixels + y * stride + x * 4, pixels + y * stride + (191 - x) * 4, 4);
}
static GameHud hud_load(void) {
     /* CokMain sprite 127, facePlNo09 -> shape 122 -> image 0x79 (normal buster form).
         Use a semantic filename so the old I69 export cannot override this portrait. */
     GameHud h = {hud_texture("I36"),hud_texture("score-frame"),hud_texture("hp-fill"),hud_texture("beck-face-no09"),
                  hud_texture("hp-back"),hud_texture("face-back"),hud_texture("face-frame"),hud_texture("hp-divider"),
                  hud_texture("score-digits"), hud_texture("call-face"), hud_texture("ray-face"),
                  hud_texture("ray-hp-fill"), hud_texture("ray-hp-divider"), hud_texture("ray-energy"), PLAYER_BECK, 0,
                  0.0f, 0.0f, 0.0f, 0, {0}, {0}, {0}, {0}, NULL, NULL, NULL, NULL};
     hud_trim_gauge_stem(h.back);
     static const int tiers[2][3] = {{200, 90, 255}, {255, 190, 30}};  /* boost violet, overcharge gold */
     for (int k = 0; k < 2; k++) {
         h.tier_fill[k] = hud_tier_texture(h.fill, tiers[k][0], tiers[k][1], tiers[k][2]);
         h.ray_tier_fill[k] = hud_tier_texture(h.ray_fill, tiers[k][0], tiers[k][1], tiers[k][2]);
         h.tier_frame[k] = hud_tier_texture(h.frame, tiers[k][0], tiers[k][1], tiers[k][2]);
     }
     health_bar_reset(&h.health_fx);
     h.alert = hud_texture("hp-alert");
     h.back_alert = hud_red_texture(h.back);
     return h;
}
static void hud_free(GameHud *hud) {
    vita2d_texture *textures[] = {hud->frame, hud->score, hud->fill, hud->portrait, hud->back,
                                 hud->face_back, hud->face_frame, hud->divider, hud->digits, hud->call_face, hud->ray_face,
                                 hud->ray_fill, hud->ray_divider, hud->ray_energy, hud->tier_fill[0], hud->tier_fill[1],
                                 hud->ray_tier_fill[0], hud->ray_tier_fill[1], hud->tier_frame[0], hud->tier_frame[1],
                                 hud->alert, hud->back_alert};
    for (unsigned index = 0; index < sizeof(textures) / sizeof(*textures); index++)
        if (textures[index]) vita2d_free_texture(textures[index]);
    *hud = (GameHud){0};
}
/* Original stage coordinates at 0.5, moved outward for the widescreen port. */
#define HUD_PL_X (88.0f + HUD_LEFT_OFFSET)
#define HUD_PL_Y 8.0f
/* A tinted texture part (the port's vita2d has no tinted part draw). */
static void hud_part(const vita2d_texture *t, float x, float y, float tx, float ty, float tw, float th, float sx,
                     float sy, unsigned color) {
    vita2d_texture_vertex *v = vita2d_pool_memalign(4 * sizeof(*v), sizeof(*v));
    if (!v) return;
    const float right = x + tw * sx, bottom = y + th * sy;
    const float tex_w = (float)vita2d_texture_get_width(t), tex_h = (float)vita2d_texture_get_height(t);
    const float u0 = tx / tex_w, u1 = (tx + tw) / tex_w, v0 = ty / tex_h, v1 = (ty + th) / tex_h;
    v[0] = (vita2d_texture_vertex){x, y, 0.5f, u0, v0};
    v[1] = (vita2d_texture_vertex){right, y, 0.5f, u1, v0};
    v[2] = (vita2d_texture_vertex){x, bottom, 0.5f, u0, v1};
    v[3] = (vita2d_texture_vertex){right, bottom, 0.5f, u1, v1};
    vita2d_draw_array_textured(t, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, v, 4, color);
}
/* A bar texture at w view pixels: cap texels at each end kept, the plain middle stretched. */
static void hud_slices(const vita2d_texture *t, float x, float y, float w, float cap, float scale, unsigned color) {
    const float tw = (float)vita2d_texture_get_width(t), th = (float)vita2d_texture_get_height(t), end = cap * scale;
    hud_part(t, x, y, 0, 0, cap, th, scale, scale, color);
    hud_part(t, x + end, y, cap, 0, tw - 2 * cap, th, (w - 2 * end) / (tw - 2 * cap), scale, color);
    hud_part(t, x + w - end, y, tw - cap, 0, cap, th, scale, scale, color);
}
/* I36 (the track and its frame): its 16 px end caps kept, the plain middle stretched. */
static void hud_track(const vita2d_texture *t, float x, float y, float w) {
    hud_slices(t, x, y, w, 32.0f, 0.5f, 0xffffffffu);
}
/* dx, dy: gaugePlShake offset of the health gauge (src/hud_fx.h). */
static void hud_draw(const GameHud *h, vita2d_pgf *font, int health, unsigned score, float dx, float dy) {
    const int synced = h->health_fx.health == health;
    const float end = health_bar_end(synced ? health_bar_displayed(&h->health_fx) : (float)health);
    const int tier = player_health_tier(health);
    /* gaugePl (sprite 226) children at 0.5 relative to (HUD_PL_X-68, HUD_PL_Y-12):
       frameHpBase at (-8,-8); its I36 at (168,112), shape bounds y=-40..40.
       gaugePlHp at (176,104), I5F bounds y=-24..24, I62 dividers every 12.
       I59 is gaugePlTransform, NOT health. */
    dx += HUD_PL_X - 20; dy += HUD_PL_Y + 4;
    const int ray = h->character == PLAYER_RAY;
    vita2d_texture *fill = ray && h->ray_fill ? h->ray_fill : h->fill;
    vita2d_texture *tier_fill = tier ? (ray && h->ray_fill ? h->ray_tier_fill : h->tier_fill)[tier - 1] : NULL;
    if (tier_fill) fill = tier_fill;
    vita2d_texture *track = tier && h->tier_frame[tier - 1] ? h->tier_frame[tier - 1] : h->frame;
    vita2d_texture *divider = ray && h->ray_divider ? h->ray_divider : h->divider;
    /* port: three separate segments (src/health_bar.h), each its own track; the fill keeps its gradient across them.
       I36's inner band (rows 17..63) is centred on the fill, as in the original. */
    /* frameHpBase 'alert' (src/health_bar.h): I42 (shape bounds 16 stage px around I36) under every segment's track,
       multiplied from (0,.75,1,.5) to (1,0,0,.75); hp-back's colour goes to red with it. Port: on all three segments. */
    const float red = health_bar_alert(&h->health_fx);
    if (red >= 0.0f && h->alert)
        for (int k = 0; k < 3; k++) {
            const float start = health_bar_segment_start(k), length = health_bar_segment_end(k) - start;
            const float overlap = k ? 0.0f : HEALTH_BAR_OVERLAP;
            hud_slices(h->alert, 92 + start + dx - overlap, 20 + dy, length + 32 + overlap, 24.0f, 1.0f,
                       hud_tint(red, 0.75f * (1.0f - red), 1.0f - red, 0.5f + 0.25f * red));
        }
    for (int k = 0; k < 3; k++) {
        const float start = health_bar_segment_start(k), length = health_bar_segment_end(k) - start;
        const float overlap = k ? 0.0f : HEALTH_BAR_OVERLAP;
        if (track) hud_track(track, 100 + start + dx - overlap, 28 + dy, length + 16 + overlap);
        else vita2d_draw_rectangle(100 + start + dx - overlap, 28 + dy, length + 16 + overlap, 40, RGBA8(0, 80, 110, 240));
    }
    const float flash = synced ? health_bar_flash(&h->health_fx) : 0.0f;
    const float echo = synced ? health_bar_echo(&h->health_fx) : 0.0f;
    for (int k = 0; k < 3; k++) {
        const float start = health_bar_segment_start(k), length = health_bar_segment_end(k) - start;
        const float filled = fminf(fmaxf(end - start, 0.0f), length), x = 108 + start + dx;
        const float overlap = k ? 0.0f : HEALTH_BAR_OVERLAP;
        if (echo > 0.0f) {
            const float previous = fminf(fmaxf(health_bar_end(h->health_fx.previous) - start, 0.0f), length);
            const int old_tier = player_health_tier((int)h->health_fx.previous);
            static const unsigned char colors[3][3] = {{0, 215, 255}, {200, 90, 255}, {255, 190, 30}};
            if (previous > 0.0f)
                vita2d_draw_rectangle(x - overlap, 36 + dy, previous + overlap, 24,
                    RGBA8(colors[old_tier][0], colors[old_tier][1], colors[old_tier][2], (int)(255 * echo)));
        }
        if (filled > 0.0f) {
            const float u = 384.0f * health_bar_borders[k], scale = HEALTH_BAR_LENGTH / 384.0f;
            if (fill && overlap)
                vita2d_draw_texture_part_scale(fill, x - overlap, 36 + dy, 0, 0, 1, 48, overlap, 0.5f);
            if (fill) vita2d_draw_texture_part_scale(fill, x, 36 + dy, u, 0, filled / scale, 48, scale, 0.5f);
            else vita2d_draw_rectangle(x - overlap, 36 + dy, filled + overlap, 24, RGBA8(0, 230, 240, 255));
            if (h->draw_energy) {
                const float width = HEALTH_BAR_WIDTH + HEALTH_BAR_OVERLAP;
                const HudEnergyQuad quad = {x - overlap, 37 + dy, filled + overlap,
                    (start + HEALTH_BAR_OVERLAP - overlap) / width,
                    (start + HEALTH_BAR_OVERLAP + filled) / width, h->health_fx.time, tier};
                h->draw_energy(h->energy_user, &quad);
            }
            if (flash > 0.0f)
                vita2d_draw_rectangle(x - overlap, 36 + dy, filled + overlap, 24, RGBA8(255, 255, 245, (int)(255 * flash)));
        }
        if (divider && filled > 0.0f)
            for (float cell = -overlap; cell < filled; cell += 6.0f) {
                const float width = fminf((float)vita2d_texture_get_width(divider), 2.0f * (filled - cell));
                vita2d_draw_texture_part_scale(divider, x + cell, 36 + dy, 0, 0, width,
                                               (float)vita2d_texture_get_height(divider), 0.5f, 0.5f);
            }
    }
    if(h->back)vita2d_draw_texture_scale(h->back,16+dx,-8+dy,0.5f,0.5f);
    if (red > 0.0f && h->back_alert)
        vita2d_draw_texture_tint_scale(h->back_alert, 16 + dx, -8 + dy, 0.5f, 0.5f, hud_tint(1, 1, 1, red));
    if(h->face_back)vita2d_draw_texture_scale(h->face_back,24+dx,12+dy,0.5f,0.5f);
    const int native = h->native_face;
    vita2d_texture *face = h->character == PLAYER_CALL ? h->call_face : h->character == PLAYER_RAY ? h->ray_face : h->portrait;
    if(face && !native)vita2d_draw_texture_scale(face,32+dx,20+dy,0.5f,0.5f);
    if(h->face_frame && !native)vita2d_draw_texture_scale(h->face_frame,20+dx,-4+dy,0.5f,0.5f);
    /* score: winScore (-208,-48) + I1 fill offset (2,25); scoreCount01..11 at (104-24k,-16), scale (0.5,0.75) of 64px. */
    if(h->score)vita2d_draw_texture_scale(h->score,649+HUD_RIGHT_OFFSET,20.5f+h->slide_y,0.5f,0.5f);
    else vita2d_draw_rectangle(649+HUD_RIGHT_OFFSET,20.5f+h->slide_y,206,32,RGBA8(0,80,110,240));
    unsigned rest=score;
    for(int k=0;k<11 && (k==0 || rest);k++,rest/=10){
        const float x=804+HUD_RIGHT_OFFSET-12*k;
        if(h->digits) {
            const float cell = vita2d_texture_get_width(h->digits) / 10.0f;
            const float height = vita2d_texture_get_height(h->digits);
            vita2d_draw_texture_part_scale(h->digits,x,24+h->slide_y,cell*(rest%10),0,cell,height,16.0f/cell,24.0f/height);
        }
        else{char d[2]={(char)('0'+rest%10),0};vita2d_pgf_draw_text(font,x,46+h->slide_y,RGBA8(255,255,255,255),0.9f,d);}
    }
}
static void hud_weapon_draw(const GameHud *h, vita2d_pgf *font, const Player *player, float dx, float dy) {
    const int call = player->character == PLAYER_CALL;
    dx += HUD_PL_X - 20; dy += HUD_PL_Y + 4;
    if (player->weapon == PLAYER_WEAPON_BUSTER && !call) return;
    const float energy = fmaxf(0, fminf(PLAYER_WEAPON_ENERGY, player->weapon_energy[player->weapon]));
    if (player->character == PLAYER_RAY && h->ray_energy) {
        /* CokRay gaugePlTransform (168,156) . gaugeEnergy (8,-8): 384x20 stage pixels, cropped to the energy */
        vita2d_draw_rectangle(108 + dx, 70 + dy, 192, 10, RGBA8(12, 25, 28, 230));
        if (energy > 0)
            vita2d_draw_texture_part_scale(h->ray_energy, 108 + dx, 70 + dy, 0, 0, 384 * energy / PLAYER_WEAPON_ENERGY,
                                           20, 0.5f, 0.5f);
        return;
    }
    /* each Mighty's colour; Call's barrier energy */
    static const unsigned colors[PLAYER_WEAPON_COUNT][3] = {{255, 120, 200}, {255, 96, 32}, {120, 210, 255}, {255, 230, 60},
        {242, 196, 36}, {120, 200, 70}, {80, 230, 200}, {190, 110, 255}, {255, 110, 170}};
    const unsigned *c = colors[player->weapon];
    vita2d_draw_rectangle(108 + dx, 76 + dy, 192, 8, RGBA8(12, 25, 28, 230));
    vita2d_draw_rectangle(108 + dx, 76 + dy, 192 * energy / PLAYER_WEAPON_ENERGY, 8, RGBA8(c[0], c[1], c[2], 255));
    char value[16];
    if (!call) {
        snprintf(value, sizeof(value), "%d", player->weapon);
        vita2d_pgf_draw_text(font, 94 + dx, 84 + dy, RGBA8(255, 255, 255, 255), .5f, value);
    }
    snprintf(value, sizeof(value), "%d", (int)ceilf(energy));
    vita2d_pgf_draw_text(font, 308 + dx, 84 + dy, RGBA8(255, 255, 255, 255), .5f, value);
}
#endif