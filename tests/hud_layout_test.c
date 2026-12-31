/* Record the Vita HUD draw calls without a GPU. Tests layout/clipping, not visual fidelity. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define PLAYER_MAX_HEALTH 20
#define RGBA8(r,g,b,a) ((void)(r),(void)(g),(void)(b),(void)(a),0u)
typedef struct { char name[160]; } vita2d_texture;
typedef int vita2d_pgf;
typedef struct { const vita2d_texture *t; float x,y,w,h,sx,sy,tx; int part; } Draw;
static vita2d_texture textures[32];
static int texture_count,draw_count;
static unsigned freed_textures;
static Draw draws[64];
static Draw rectangles[64];
static int rectangle_count;
static unsigned char backing[216][256][4];
typedef struct { float x, y, z; unsigned color; } vita2d_color_vertex;
typedef struct { float x, y, z, u, v; } vita2d_texture_vertex;
#define SCE_GXM_PRIMITIVE_TRIANGLES 0
#define SCE_GXM_PRIMITIVE_TRIANGLE_STRIP 1
static unsigned vita2d_texture_get_width(const vita2d_texture *t) {
    return strstr(t->name, "hp-back") ? 256 : strstr(t->name, "score-digits") ? 640 : 384;
}
static unsigned vita2d_texture_get_height(const vita2d_texture *t) {
    return strstr(t->name, "hp-back") ? 216 : strstr(t->name, "score-digits") ? 64 : 48;
}
static unsigned vita2d_texture_get_stride(const vita2d_texture *t) { return vita2d_texture_get_width(t) * 4; }
static void *vita2d_texture_get_datap(const vita2d_texture *t) { (void)t; return backing; }
static vita2d_texture *vita2d_create_empty_texture(unsigned w, unsigned h) { (void)w; (void)h; return NULL; }
static void *vita2d_pool_memalign(unsigned size, unsigned alignment) {
    static vita2d_color_vertex pool[4096];
    (void)alignment;
    assert(size <= sizeof(pool));
    return pool;
}
/* A tinted quad as one draw: w its output width. */
static void vita2d_draw_array_textured(const vita2d_texture *t, int mode, const vita2d_texture_vertex *v, size_t count,
                                       unsigned color) {
    (void)color;
    assert(mode == SCE_GXM_PRIMITIVE_TRIANGLE_STRIP && count == 4 && draw_count < 64);
    assert(v[0].x == v[2].x && v[1].x == v[3].x);  /* vertical ends */
    const float h = (v[2].v - v[0].v) * 48;
    draws[draw_count++] = (Draw){t, v[0].x, v[0].y, v[1].x - v[0].x, h, 1, (v[2].y - v[0].y) / h, v[0].u * 384, 1};
}
static vita2d_texture *vita2d_load_PNG_file(const char *path) {
    assert(texture_count<32);
    vita2d_texture *t=&textures[texture_count++];
    snprintf(t->name,sizeof(t->name),"%s",path);
    return t;
}
static void vita2d_free_texture(vita2d_texture *texture) {
    const int index = (int)(texture - textures);
    assert(index >= 0 && index < texture_count && !(freed_textures & (1u << index)));
    freed_textures |= 1u << index;
}
static void vita2d_draw_texture_scale(const vita2d_texture *t,float x,float y,float sx,float sy) {
    assert(draw_count<64);draws[draw_count++]=(Draw){t,x,y,0,0,sx,sy,0,0};
}
static void vita2d_draw_texture_tint_scale(const vita2d_texture *t,float x,float y,float sx,float sy,unsigned c) {
    (void)c;
    vita2d_draw_texture_scale(t,x,y,sx,sy);
}
static void vita2d_draw_texture_part_scale(const vita2d_texture *t,float x,float y,float tx,float ty,float w,float h,float sx,float sy) {
    assert(ty==0 && draw_count<64);
    draws[draw_count++]=(Draw){t,x,y,w,h,sx,sy,tx,1};
}
static void vita2d_draw_rectangle(float x,float y,float w,float h,unsigned c) {
    (void)c;
    assert(rectangle_count < 64);
    rectangles[rectangle_count++] = (Draw){.x=x, .y=y, .w=w, .h=h};
}
static void vita2d_pgf_draw_text(vita2d_pgf *f,float x,float y,unsigned c,float s,const char *v) {
    (void)f;(void)x;(void)y;(void)c;(void)s;(void)v;
}
#include "hud_vita.h"
static HudEnergyQuad energy[3];
static int energy_count;
static void record_energy(void *user, const HudEnergyQuad *quad) {
    (void)user;
    assert(energy_count < 3);
    energy[energy_count++] = *quad;
    assert(fabsf(quad->u0 - (quad->x - 100) / 204) < .00001f);
    assert(fabsf(quad->u1 - (quad->x + quad->width - 100) / 204) < .00001f);
    assert(quad->y == 49);
}
int main(void) {
    for (unsigned y = 0; y < 216; y++)
        for (unsigned x = 0; x < 256; x++) backing[y][x][0] = (unsigned char)x;
    GameHud h=hud_load();
    assert(backing[88][182][0] == 9 && backing[144][182][0] == 182 && backing[77][182][0] == 182);
    h.draw_energy = record_energy;
    for(int i=0;i<texture_count;i++)assert(!strstr(textures[i].name,"I59") && !strstr(textures[i].name,"I42"));
    const int values[]={20,10,0,-1,100,40,50};
    for(unsigned n=0;n<sizeof(values)/sizeof(values[0]);n++) {
        draw_count=0;rectangle_count=0;energy_count=0;hud_draw(&h,NULL,values[n],10575,0,0);
        int fill=0,portrait=-1,frame=-1,dividers=0,digits=0,tracks=0;
        float filled=0, fill_right=0;
        for(int i=0;i<draw_count;i++) {
            const Draw *d=&draws[i];
            if(d->t==h.frame) tracks++;
            if(d->t==h.fill) {
                assert(d->part && d->h==48 && d->y==48 && d->sy==0.5f);
                if (d->sx == HEALTH_BAR_OVERLAP) {
                    assert(d->x == 100 && d->w == 1);
                    continue;
                }
                /* each piece sits in its own segment, with a gap before the next */
                assert(fabsf(d->x - (fill ? fill_right + HEALTH_BAR_GAP : 112)) < .01f);
                fill++; filled += d->w*d->sx; fill_right = d->x + d->w*d->sx;
            }
            if(d->t==h.portrait){portrait=i;assert(d->x==36 && d->y==32 && d->sx==0.5f && d->sy==0.5f);}
            if(d->t==h.face_frame)frame=i;
            if(d->t==h.divider){dividers++;assert(fill && d->x+d->w*d->sx<=fill_right+.01f);}  /* never over the empty track */
            if(d->t==h.score)assert(d->x==733 && d->sx==0.5f && d->x+412*d->sx==939);
            if(d->t==h.back)assert(d->x==20 && d->y==4);
            if(d->t==h.digits) {
                /* 10575 right to left, 12 view pixels apart; frames num0..num9 64 px apart. */
                static const int expect[]={5,7,5,0,1};
                assert(digits<5 && d->x==888-12*digits && d->y==24 && d->tx==64*expect[digits] && d->w==64);
                digits++;
            }
        }
        assert(tracks==9);  /* three segments of three slices */
        assert(fabsf(filled-HEALTH_BAR_LENGTH*health_bar_fraction(values[n]))<.01f);
        assert(fill==(values[n]<=0?0:values[n]<=20?1:values[n]<=40?2:3));
        assert(portrait>=0 && frame>portrait);
        const int underlap_cells = filled > 0 ? 2 : 0;
        assert(dividers >= (int)(filled/6.0f) + underlap_cells &&
               dividers <= (int)(filled/6.0f) + underlap_cells + 3);
        assert(digits==5 && energy_count == fill);
        int back = -1;
        for (int i = 0; i < draw_count; i++) if (draws[i].t == h.back) back = i;
        assert(back >= 0 && back < portrait && (fill == 0 || draws[back - 1].t == h.divider));
    }
    draw_count=0;energy_count=0;hud_draw(&h,NULL,20,0,0,0);
    int zero_digits=0;
    for(int i=0;i<draw_count;i++)zero_digits+=draws[i].t==h.digits;
    assert(zero_digits==1);
    /* The score keeps its own slide, not the health gauge's damage shake; long scores still fit. */
    h.draw_energy = NULL;
    h.slide_y = -32;
    draw_count = 0;
    hud_draw(&h, NULL, 20, 4294967295u, 2, -3);
    int long_digits = 0;
    for (int i = 0; i < draw_count; i++) {
        const Draw *d = &draws[i];
        if (d->t == h.portrait) assert(d->x == 38 && d->y == 29);
        if (d->t == h.score) assert(d->x == 733 && d->y == -11.5f);
        if (d->t == h.digits) {
            assert(d->x >= 733 && d->x + d->w * d->sx <= 939 && d->y == -8);
            long_digits++;
        }
    }
    assert(long_digits == 10);
    h.slide_y = 0;
    h.draw_energy = record_energy;
    /* Call and Ray: their own portrait in Beck's place where the form tray is Beck's (CokMain) */
    for (int character = PLAYER_BECK; character <= PLAYER_RAY; character++) {
        const vita2d_texture *face = character == PLAYER_CALL ? h.call_face : character == PLAYER_RAY ? h.ray_face : h.portrait;
        h.character = character;
        h.native_face = 0;
        for (int tier = 0; tier < 3; tier++) {
            draw_count = energy_count = 0;
            hud_draw(&h, NULL, (tier + 1) * 20, 0, 0, 0);
            int faces = 0;
            for (int i = 0; i < draw_count; i++) {
                if (face != h.portrait) assert(draws[i].t != h.portrait);
                if (draws[i].t == face) faces++, assert(draws[i].x == 36 && draws[i].y == 32);
            }
            assert(faces == 1 && energy_count == tier + 1);
            for (int i = 0; i < energy_count; i++) assert(energy[i].tier == tier);
        }
    }
    /* Ray on CokRay's tray: the tray draws her code's portrait; CokRay's own health fill and dividers */
    h.native_face = 1;
    draw_count = energy_count = 0;
    hud_draw(&h, NULL, 10, 0, 0, 0);
    int ray_fill = 0, ray_dividers = 0;
    for (int i = 0; i < draw_count; i++) {
        assert(draws[i].t != h.ray_face && draws[i].t != h.face_frame && draws[i].t != h.fill && draws[i].t != h.divider);
        if (draws[i].t == h.ray_fill && draws[i].sx != HEALTH_BAR_OVERLAP)
            ray_fill++, assert(draws[i].x == 112 && draws[i].y == 48 &&
                               fabsf(draws[i].w * draws[i].sx - HEALTH_BAR_LENGTH * .25f) < .01f);
        ray_dividers += draws[i].t == h.ray_divider;
    }
    assert(ray_fill == 1 && ray_dividers >= 10 && energy_count == 1);
    h.character = PLAYER_BECK;
    draw_count = energy_count = 0;
    hud_draw(&h, NULL, 20, 0, 0, 0);
    for (int i = 0; i < draw_count; i++) assert(draws[i].t != h.portrait && draws[i].t != h.face_frame);
    h.native_face = 0;
    Player player = {0};
    rectangle_count = 0;
    hud_weapon_draw(&h, NULL, &player, 0, 0);
    assert(rectangle_count == 0);
    player.weapon = PLAYER_WEAPON_MIC;
    const float energy[] = {100, 37.5f, 0, -10, 120};
    for (unsigned index = 0; index < sizeof(energy) / sizeof(energy[0]); index++) {
        rectangle_count = 0;
        player.weapon_energy[PLAYER_WEAPON_MIC] = energy[index];
        hud_weapon_draw(&h, NULL, &player, 2, -3);
        assert(rectangle_count == 2 && rectangles[0].x == 114 && rectangles[0].y == 85);
        assert(rectangles[0].w == 192 && rectangles[0].h == 8);
        assert(fabsf(rectangles[1].w - 192 * fmaxf(0, fminf(100, energy[index])) / 100) < .001f);
    }
    /* Ray: CokRay's gaugeEnergy bitmap at gaugePl (176,148), cropped to the energy */
    player.character = PLAYER_RAY;
    player.weapon_energy[PLAYER_WEAPON_MIC] = 50;
    rectangle_count = draw_count = 0;
    hud_weapon_draw(&h, NULL, &player, 2, -3);
    assert(rectangle_count == 1 && rectangles[0].x == 114 && rectangles[0].y == 79 && rectangles[0].h == 10);
    assert(draw_count == 1 && draws[0].t == h.ray_energy && draws[0].w == 192 && draws[0].h == 20 && draws[0].y == 79);
    hud_free(&h);
    assert(freed_textures == 32767 && !h.frame && !h.portrait && !h.divider && !h.digits && !h.ray_face && !h.alert);
    hud_free(&h);
    assert(freed_textures == 32767);
    h = hud_load();
    hud_free(&h);
    assert(freed_textures == 1073741823u);
    /* Aurora transitions: gains ease for .55 s; damage drops at once with a .7 s echo. */
    assert(health_bar_fraction(20) == .5f && health_bar_fraction(40) == .75f && health_bar_fraction(60) == 1.0f);
    assert(health_bar_fraction(30) == .625f && health_bar_fraction(99) == 1.0f && health_bar_fraction(-3) == 0.0f);
    Player beck = {.health = 20};
    HealthBarFx fx;
    health_bar_reset(&fx);
    health_bar_update(&fx, &beck, 1 / 60.0f);
    assert(fx.tier == 0 && fx.change < 0 && health_bar_flash(&fx) == 0.0f && health_bar_displayed(&fx) == 20);
    beck.health = 42;  /* a stock item: straight into overcharge */
    health_bar_update(&fx, &beck, 1 / 60.0f);
    assert(fx.tier == 2 && fx.change == 0.0f && health_bar_flash(&fx) == .2f && health_bar_displayed(&fx) == 20);
    health_bar_update(&fx, &beck, .275f);
    assert(fabsf(health_bar_displayed(&fx) - 39.25f) < .001f);
    health_bar_update(&fx, &beck, .275f);
    assert(health_bar_displayed(&fx) == 42 && health_bar_flash(&fx) == 0);
    beck.health = 38;  /* a drop without a hit (stage reset) does not animate; a hit does */
    health_bar_update(&fx, &beck, 1.0f);
    assert(fx.tier == 1 && fx.change < 0 && health_bar_echo(&fx) == 0 && health_bar_displayed(&fx) == 38);
    beck.health = 42;
    health_bar_update(&fx, &beck, 1.0f);
    beck.health = 39;
    beck.hurt_time = .3f;
    health_bar_update(&fx, &beck, 1 / 60.0f);
    assert(fx.tier == 1 && fx.change < 0 && health_bar_displayed(&fx) == 39 && health_bar_echo(&fx) == .4f);
    health_bar_update(&fx, &beck, .7f);
    assert(health_bar_echo(&fx) == 0);
    beck.health = 37;
    beck.hurt_time = 0.0f;
    beck.events[beck.event_count++] = (PlayerEvent){.type = PEV_HURT};  /* No Knockback */
    health_bar_update(&fx, &beck, 1 / 60.0f);
    assert(health_bar_displayed(&fx) == 37 && health_bar_echo(&fx) == .4f);
    beck.event_count = 0;
    beck.health = 0;
    health_bar_update(&fx, &beck, 0);
    beck.health = 20;
    health_bar_update(&fx, &beck, 0);
    assert(health_bar_displayed(&fx) == 20 && health_bar_echo(&fx) == 0 && health_bar_flash(&fx) == 0);
    GameHud bare = {0};
    bare.health_fx = fx;
    draw_count = rectangle_count = 0;
    hud_draw(&bare, NULL, 39, 0, 0, 0);
    assert(rectangle_count > 0);
    /* Moribund: frameHpBase 'alert' cyan -> red over 12 frames, held, back over 12, looping; it stops red once dead. */
    Player low = {.health = 5, .moribund = 1};
    health_bar_reset(&fx);
    assert(health_bar_alert(&fx) < 0.0f);
    health_bar_update(&fx, &low, 1 / 60.0f);
    assert(health_bar_alert(&fx) == 0.0f);
    health_bar_update(&fx, &low, 6 / 60.0f);
    assert(fabsf(health_bar_alert(&fx) - .5f) < .01f);
    health_bar_update(&fx, &low, 10 / 60.0f);
    assert(health_bar_alert(&fx) == 1.0f);
    health_bar_update(&fx, &low, 12 / 60.0f);
    assert(fabsf(health_bar_alert(&fx) - .5f) < .01f);
    low.health = 0;
    for (int i = 0; i < 120; i++) health_bar_update(&fx, &low, 1 / 60.0f);
    assert(fx.alert == 12.0f && health_bar_alert(&fx) == 1.0f);
    low.health = 20, low.moribund = 0;
    health_bar_update(&fx, &low, 1 / 60.0f);
    assert(health_bar_alert(&fx) < 0.0f);
    texture_count = 0, freed_textures = 0;
    h = hud_load();
    low.health = 5, low.moribund = 1;
    health_bar_update(&h.health_fx, &low, 1 / 60.0f);
    health_bar_update(&h.health_fx, &low, 1 / 60.0f);
    draw_count = 0;
    hud_draw(&h, NULL, 5, 0, 0, 0);
    int glows = 0, first_track = -1;
    for (int i = 0; i < draw_count; i++) {
        if (draws[i].t == h.frame && first_track < 0) first_track = i;
        if (draws[i].t == h.alert) glows++, assert(first_track < 0);  /* under the tracks */
    }
    assert(glows == 9 && first_track == 9);
    low.moribund = 0;
    health_bar_update(&h.health_fx, &low, 1 / 60.0f);
    draw_count = 0;
    hud_draw(&h, NULL, 5, 0, 0, 0);
    for (int i = 0; i < draw_count; i++) assert(draws[i].t != h.alert);
    hud_free(&h);
    puts("HUD health clipping, layout and resource reload passed");
    return 0;
}