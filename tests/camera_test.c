/* Camera regression; optional door asset checks the complete projected outline. */
#include <assert.h>
#include <stdio.h>
#include "viewer.h"
#include "character.h"
#include <stdlib.h>

static void first_screen(float rate, int facing) {
    Camera cam={.tutorial_limits=1};
    const float dt=1.0f/rate, step=500.0f*dt;
    float y=facing>0?4800.0f:5500.0f;
    camera_follow(&cam,0,y,0,facing,10);
    float largest=0;
    for(int i=0;i<(int)(1.4f*rate);i++) {
        const int old_zone=cam.zone;
        const float before=cam.pos[1];
        y+=step*facing;
        camera_follow(&cam,0,y,0,facing,dt);
        const float delta=fabsf(cam.pos[1]-before);
        if(delta>largest)largest=delta;
        if(old_zone!=cam.zone)
            printf("%.0f Hz facing %d: y %.3f zone %d -> %d camera step %.3f (walk step %.3f)\n",
                   rate,facing,y,old_zone,cam.zone,delta,step);
        /* Both overlapping zones permit the same horizontal target here. A zone
           priority change must not discard the accumulated follow-camera lag. */
        assert(delta<=step+0.1f);
        assert(fabsf(cam.pos[0]+PLAY_CAMERA_DISTANCE)<0.01f);
        assert(fabsf(cam.pos[2]-PLAY_CAMERA_HEIGHT)<0.01f);
    }
    printf("largest camera step %.3f\n",largest);
}

static void bounds_culling(void) {
    Camera camera = {0};
    View view;
    camera_view(&camera, &view);
    LevelBounds bounds = {{100, 100, -1000}, {110, 110, 1000}};
    LevelBatch batch = {.vertex_count = 2, .center = {105, 105, 0}, .radius = 1001};
    Level level = {.batch_count = 1, .batches = &batch, .batch_bounds = &bounds};
    assert(view_visible(&view, &camera, batch.center, batch.radius));
    assert(!view_batch_visible(&view, &camera, &level, 0));
    int16_t mover = 0;
    level.batch_mover = &mover;
    assert(view_batch_visible(&view, &camera, &level, 0));
    level.batch_mover = NULL;
    level.batch_bounds = NULL;
    assert(view_batch_visible(&view, &camera, &level, 0));
    bounds = (LevelBounds){{16, -1, -1}, {16, 1, 1}};
    assert(view_bounds_visible(&view, &camera, &bounds));
    bounds.max[0] = bounds.min[0] = 15;
    assert(!view_bounds_visible(&view, &camera, &bounds));
    camera.draw_distance = 100;
    bounds = (LevelBounds){{100, -1, -1}, {101, 1, 1}};
    assert(view_bounds_visible(&view, &camera, &bounds));
    bounds.min[0] = 101;
    assert(!view_bounds_visible(&view, &camera, &bounds));
    camera.draw_distance = 0;
    for (int angle = 0; angle < 20; angle++) {
        camera.yaw = angle * 0.31f;
        camera.pitch = angle * 0.07f;
        camera.roll = angle * 0.13f;
        camera_view(&camera, &view);
        for (int horizontal = -1; horizontal <= 1; horizontal++)
            for (int vertical = -1; vertical <= 1; vertical++) {
                for (int axis = 0; axis < 3; axis++) {
                    const float point = 200 * (view.forward[axis] + horizontal * view.right[axis] / view.sx +
                                              vertical * view.up[axis] / view.sy);
                    bounds.min[axis] = point - 0.01f;
                    bounds.max[axis] = point + 0.01f;
                }
                assert(view_bounds_visible(&view, &camera, &bounds));
            }
    }
}

static void reflection_projection(void) {
    const float plane = -95.852234f;
    for (int step = 0; step < 3; step++) {
        Camera main = {.pos = {-2100, 11500 + step * 150, 260 + step * 40},
                       .yaw = .04f * step, .pitch = -.08f, .roll = .025f * step};
        View view, reflected;
        Camera eye;
        camera_view(&main, &view);
        assert(view_planar_reflection(&view, &main, plane, &reflected, &eye));
        assert(eye.pos[2] == 2 * plane - main.pos[2] && view.sx == reflected.sx && view.sy == reflected.sy);
        for (int side = -1; side <= 1; side++) {
            const float p[] = {-500, 11649, plane + side * 72};
            const float mirror[] = {p[0], p[1], 2 * plane - p[2]};
            float a[4], b[4];
            for (int col = 0; col < 4; col++) {
                a[col] = view.matrix[12 + col];
                b[col] = reflected.matrix[12 + col];
                for (int row = 0; row < 3; row++) {
                    a[col] += mirror[row] * view.matrix[row * 4 + col];
                    b[col] += p[row] * reflected.matrix[row * 4 + col];
                }
            }
            assert(b[3] > 0);
            assert(fabsf(a[0] - b[0]) < .001f && fabsf(a[1] - b[1]) < .001f && fabsf(a[3] - b[3]) < .001f);
            if (!side) assert(fabsf(b[2] - b[3]) < .001f);
            else if (side > 0) assert(b[2] > 0 && b[2] < b[3]);
            else assert(b[2] > b[3]);
        }
        main.pos[2] = plane - 1;
        assert(!view_planar_reflection(&view, &main, plane, &reflected, &eye));
    }
}

static void look_around(void) {
    Camera normal = {0}, look = {0};
    camera_snap(&normal, 0, 10000, 384, 1);
    look = normal;
    camera_follow_look(&look, 0, 10000, 384, 1, 1, 1, 10);
    assert(fabsf(look.pos[1] - normal.pos[1] - PLAY_CAMERA_LOOK_HORIZONTAL) < 0.01f);
    assert(fabsf(look.pos[2] - normal.pos[2] - PLAY_CAMERA_LOOK_VERTICAL) < 0.01f);
    assert(look.pos[0] == normal.pos[0] && look.yaw == normal.yaw && look.pitch == normal.pitch);
    for (int frame = 0; frame < 180; frame++) camera_follow(&look, 0, 10000, 384, 1, 1.0f / 60);
    assert(fabsf(look.pos[1] - normal.pos[1]) < 0.1f && fabsf(look.pos[2] - normal.pos[2]) < 0.1f);
    assert(camera_look_axis(0.14f) == 0 && camera_look_axis(-0.15f) == 0);
    assert(camera_look_axis(2) == 1 && camera_look_axis(-2) == -1);
    const float positions[] = {3456, 62920, 64000};
    for (unsigned position = 0; position < sizeof(positions) / sizeof(positions[0]); position++) {
        normal = (Camera){.tutorial_limits = 1};
        camera_snap(&normal, 0, positions[position], 448, 1);
        for (int direction = -1; direction <= 1; direction += 2) {
            look = normal;
            camera_follow_look(&look, 0, positions[position], 448, 1, direction, direction, 10);
            assert(look.zone == normal.zone);
            assert(look.pos[1] >= TUTORIAL_CAMERA_LEFT);
            if (position == 1) assert(look.pos[1] <= normal.pos[1] + 0.01f);
            if (position == 2) {
                assert(fabsf(look.pos[1] - normal.pos[1]) < 0.01f);
                assert(fabsf(look.pos[2] - normal.pos[2]) < 0.01f);
            }
            camera_snap(&look, 0, positions[position], 448, 1);
            assert(fabsf(look.pos[1] - normal.pos[1]) < 0.01f);
            assert(fabsf(look.pos[2] - normal.pos[2]) < 0.01f);
        }
    }
    CameraZone zone = {.box = {9000, 0, 11000, 1200}, .flags = 3, .speed = 6};
    look = (Camera){.zones = &zone, .zone_count = 1};
    camera_follow_look(&look, 0, 10000, 384, 1, 1, 1, 10);
    assert(look.zone == 1);
    assert(fabsf(look.pos[1] - camera_zone_target(&zone, 10600)) < 0.01f);
    zone.flags = 15;
    zone.box[1] = -2000;
    zone.box[3] = 1400;
    normal = (Camera){.zones = &zone, .zone_count = 1};
    camera_snap(&normal, 0, 10000, 384, 1);
    look = normal;
    camera_follow_look(&look, 0, 10000, 384, 1, 0, 1, 10);
    assert(look.pos[2] > normal.pos[2]);
    assert(look.pos[2] <= zone.box[3] - PLAY_CAMERA_DISTANCE / VIEW_SY + 0.01f);
    zone.box[1] = 300;
    zone.box[3] = 1200;
    for (int direction = -1; direction <= 1; direction += 2) {
        look = normal;
        camera_follow_look(&look, 0, 10000, 384, 1, 0, direction, 10);
        assert(fabsf(look.pos[2] - normal.pos[2]) < 0.01f);
    }
    puts("look-around is bounded, respects stage limits, and returns to follow");
}

/* Stage zones with the original MN9CameraSideScrolling framing: Power Plant start volume (MN9CameraLimits_7,
   no extra offset, left and both vertical limits, near face X -256) and a tilted, pulled back volume. */
static void zone_framing(void) {
    const CameraZone start[] = {{{1889, -257, 11999, 639}, 13 | CAMERA_ZONE_FRAMING, 0, 4, {0, 0, 0, -256},
                                 {1889, -257, 11999, 639}, 0, 0, 0, 0}};
    Camera cam = {.zones = start, .zone_count = 1};
    camera_snap(&cam, 0, 2000, 0, 1);
    const float vtest = 47.0f * 0.017453f / 1.725f / 2.0f;
    /* Pawn centre 64 is below the bottom limit: the view's lower edge rests on the volume bottom at its near face
       (camera ~190 above the floor, as in the reference level start); the left edge rests on the volume's left. */
    assert(fabsf(cam.pos[0] + 2100) < .01f && fabsf(cam.pos[2] - (-257 + 1844 * tanf(vtest))) < .1f);
    assert(cam.pitch == 0 && fabsf(cam.pos[1] - (1889 + 1844 / VIEW_SX)) < .1f);
    const CameraZone tilted[] = {{{0, -5000, 20000, 5000}, 4 | CAMERA_ZONE_FRAMING, 0, 4,
                                  {-600, 300, -455 * 6.2831853f / 65536, -1024}, {0, -5000, 20000, 5000}, 0, 0, 0, 0}};
    cam = (Camera){.zones = tilted, .zone_count = 1};
    camera_snap(&cam, 0, 9000, 100, -1);
    assert(fabsf(cam.pos[0] + 2700) < .01f && fabsf(cam.pos[2] - 464) < .01f);
    assert(fabsf(cam.pitch + 455 * 6.2831853f / 65536) < 1e-6f);
    /* Easing into a new zone's rotation instead of a cut. */
    cam.pitch = 0;
    camera_follow(&cam, 0, 9000, 100, -1, 1.0f / 60);
    assert(cam.pitch < 0 && cam.pitch > -455 * 6.2831853f / 65536);
    /* Power Plant MN9CameraLimits_4: touched through its own tall volume, limited by TriggerVolume_1's bounds
       (top 760): Beck on the pipe at feet 704 keeps the camera down at the corridor framing. */
    const CameraZone linked[] = {{{23788, -1752, 32788, 2904}, 13 | CAMERA_ZONE_FRAMING, 0, 4,
                                  {-400, 0, -910 * 6.2831853f / 65536, -128}, {23047, -440, 32473, 760}, 0, 0, 0, 0}};
    cam = (Camera){.zones = linked, .zone_count = 1};
    camera_snap(&cam, 0, 25600, 704, 1);
    const float top = 760 - 2372 * tanf(vtest - 910 * 6.2831853f / 65536);
    assert(fabsf(cam.pos[2] - top) < .1f);
    /* Water Works start (MN9CameraLimits_4, CameraTooTallPriority Top): the height is pinned to the top framing. */
    const float p4 = -728 * 6.2831853f / 65536;
    CameraZone pinned[] = {{{568, -288, 8760, 736}, 9 | CAMERA_ZONE_FRAMING, 0, 4, {0, 0, p4, -256},
                            {568, -288, 8760, 736}, 3, 0, 0, 0}};
    cam = (Camera){.zones = pinned, .zone_count = 1};
    camera_snap(&cam, 0, 1291, 0, 1);
    assert(fabsf(cam.pos[2] - (736 - 1844 * tanf(vtest + p4))) < .1f);
    camera_snap(&cam, 0, 1291, -200, 1);
    assert(fabsf(cam.pos[2] - (736 - 1844 * tanf(vtest + p4))) < .1f);
    /* Horizontal ForceZoom (left and right limits): the view spans the limit box's width at its near face. */
    pinned[0] = (CameraZone){{0, -500, 4000, 500}, 3 | CAMERA_ZONE_FRAMING, 0, 4, {0, 0, 0, -256}, {0, -500, 4000, 500},
                             0, 2, 0, 0};
    camera_snap(&cam, 0, 1000, 0, 1);
    assert(fabsf(cam.pos[0] - (-256 - 2000 * VIEW_SX)) < .1f && fabsf(cam.pos[1] - 2000) < .1f);
    /* Static CameraTooWidePriority Middle applies only when both view edges cannot fit inside the limits. */
    pinned[0] = (CameraZone){{0, -5000, 4000, 5000}, 3 | CAMERA_ZONE_FRAMING | CAMERA_ZONE_CENTER_Y, 0, 4,
                             {0, 0, 0, -256}, {0, -5000, 4000, 5000}, 0, 0, 0, 0};
    camera_snap(&cam, 0, 1200, 0, 1);
    assert(fabsf(cam.pos[1] - (1200 + PLAY_CAMERA_LOOKAHEAD)) < .1f);
    pinned[0].limit[0] = 1900;
    pinned[0].limit[2] = 2100;
    for (int facing = -1; facing <= 1; facing += 2) {
        camera_snap(&cam, 0, 1200, 0, facing);
        assert(fabsf(cam.pos[1] - 2000) < .1f);
    }
    /* Mine, out of the first shaft (MN9PlayerPawn camera limits list): leaving the priority-1 side passage while
       still inside the shaft volume falls back to the corridor, the last volume touched, not to the smaller shaft. */
    const CameraZone mine[] = {
        {{5271, 13118, 6761, 14850}, 7 | CAMERA_ZONE_FRAMING, 0, 4, {0, 0, 0, -256}, {5271, 13118, 6761, 14850}, 0, 2, 0, 0},
        {{6174, 13828, 6594, 14364}, 12 | CAMERA_ZONE_FRAMING, 1, 4, {0, 0, 0, -896}, {6155, 13750, 6853, 14422}, 0, 0, 0, 0},
        {{6442, 12972, 8246, 14612}, 15 | CAMERA_ZONE_FRAMING, 0, 4, {0, 0, 0, -256}, {6442, 12972, 8246, 14612}, 0, 2, 0, 0}};
    cam = (Camera){.zones = mine, .zone_count = 3};
    camera_snap(&cam, 0, 6250, 13953, 1);
    assert(cam.zone == 2);
    float last = cam.pos[1];
    for (float y = 6250; y < 6900; y += 500.0f / 60) {
        camera_follow(&cam, 0, y, 13953, 1, 1.0f / 60);
        assert(cam.pos[1] >= last - .01f);
        last = cam.pos[1];
    }
    assert(cam.zone == 3);
}

static void city_lower_street(void) {
    /* The exported MN9CameraLimits_2, with its original brush and framing bounds unchanged. */
    const CameraZone street = {
        .box = {32096, -1056, 33760, -32}, .flags = 5 | CAMERA_ZONE_FRAMING, .speed = 4,
        .view = {-650, -50, PLAY_CAMERA_PITCH, -512}, .limit = {32096, -1056, 33760, -32},
        .zoom_speed = 1.5f, .rotation_speed = 1,
    };
    for (int hz = 30; hz <= 60; hz += 30) {
        Camera cam = {.zones = &street, .zone_count = 1};
        cam.pawn_touch_zones = camera_tutorial_mask(&cam, 1ull << TUTORIAL_LOWER_STREET_ZONE);
        assert(cam.pawn_touch_zones == 1);
        camera_snap(&cam, 0, 33250, -896, -1);
        const float dt = 1.0f / hz;
        for (float y = 33250; y > 32066; y -= 500 * dt) {
            camera_follow(&cam, 0, y, -896, -1, dt);
            assert(cam.zone == 1);
        }
        const Camera before_wall = cam;
        for (int f = 0; f < hz; f++) {
            camera_follow(&cam, 0, 32066, -896, -1, dt);
            assert(cam.zone == 1);
        }
        assert(fabsf(cam.pos[0] - before_wall.pos[0]) < .01f && fabsf(cam.pos[1] - before_wall.pos[1]) < .1f);
        assert(fabsf(cam.pos[2] - before_wall.pos[2]) < .01f && cam.pitch == before_wall.pitch);
        camera_follow(&cam, 0, 32061, -896, -1, dt);
        assert(cam.zone == 0); /* no overlap once the cylinder clears the left edge */
        camera_follow(&cam, 0, 33790, -896, -1, dt);
        assert(cam.zone == 1); /* enters on cylinder contact from the right */
        camera_follow(&cam, 0, 33790, -31, -1, dt);
        assert(cam.zone == 0); /* above the volume, including the cylinder's underside */
    }
}

int main(int argc, char **argv) {
    setbuf(stdout,NULL);
    zone_framing();
    city_lower_street();
    look_around();
    bounds_culling();
    reflection_projection();
    first_screen(60,1); first_screen(60,-1);
    first_screen(120,1); first_screen(120,-1);
    first_screen(30,1); first_screen(30,-1);
    /* Respawn: dying far ahead of the checkpoint cuts straight back instead of scrolling at the speed limit. */
    {
        Camera far={.tutorial_limits=1}, settled={.tutorial_limits=1};
        camera_follow(&far,0,52000,384,1,10);
        camera_snap(&far,0,6000,384,1);
        camera_follow(&settled,0,6000,384,1,10);
        camera_follow(&settled,0,6000,384,1,10);
        assert(fabsf(far.pos[1]-settled.pos[1])<0.5f && fabsf(far.pos[2]-settled.pos[2])<0.5f);
    }
    /* Hold at the edge, then transition smoothly rather than treating a volume as a cut. */
    Camera cam={.tutorial_limits=1};
    camera_follow(&cam,0,15000,384,1,10);
    const float hold=cam.pos[1];
    camera_follow(&cam,0,15200,384,1,10);
    assert(fabsf(cam.pos[1]-hold)<0.1f);
    camera_follow(&cam,0,15800,384,1,1.0f/60);
    assert(cam.pos[1]>hold && cam.pos[1]<=hold+PLAY_CAMERA_MAX_SPEED/60+0.01f);
    for(int f=0;f<120;f++)camera_follow(&cam,0,15800,384,1,1.0f/60);
    assert(cam.pos[1]>hold+500);
      /* The entrance reference crops part of the ring, not the whole arch. Check
          the right-hand side of its foreground bounds (Y~3148), rather than forcing
          the centre of its frontmost face (Y~3021) to remain onscreen. */
     cam=(Camera){.tutorial_limits=1};
     camera_follow(&cam,0,3456,0,1,10);
     View view;camera_view(&cam,&view);
    const float point[3]={-750,3148,232};
     float clip[4]={0};
     for(int j=0;j<4;j++) {
          clip[j]=view.matrix[12+j];
          for(int k=0;k<3;k++)clip[j]+=point[k]*view.matrix[k*4+j];
     }
     assert(clip[3]>VIEW_NEAR && clip[0]/clip[3]>-1 && clip[0]/clip[3]<-0.4f);
     assert(fabsf(clip[1]/clip[3])<1);
     assert(view_visible(&view,&cam,point,20));
     /* Both overlapping start zones must have identical unrestricted follow targets
         near the truck; this preserves the 00.17 jump fix with the new lens. */
     assert(camera_zone_target(&tutorial_camera_zones[0],5500)==
              camera_zone_target(&tutorial_camera_zones[30],5500));
    puts("camera continuity and bounded hand-off passed");
    const float approach[] = {62600, 62845, 62920};
    for (unsigned position = 0; position < sizeof(approach)/sizeof(approach[0]); position++) {
        Camera entrance = {.tutorial_limits=1};
        camera_snap(&entrance, 0, approach[position], 448, 1);
        View doorway_view;
        camera_view(&entrance, &doorway_view);
        const float door[3] = {-52.911f, 63038.898f, 650};
        float projected[4] = {0};
        for (int axis = 0; axis < 4; axis++) {
            projected[axis] = doorway_view.matrix[12+axis];
            for (int component = 0; component < 3; component++)
                projected[axis] += door[component]*doorway_view.matrix[component*4+axis];
        }
        assert(projected[3] > VIEW_NEAR);
        assert(projected[0]/projected[3] > 0.85f && projected[0]/projected[3] < 0.89f);
        const float stopped = entrance.pos[1];
        camera_snap(&entrance, 0, approach[position], 448, -1);
        assert(fabsf(entrance.pos[1]-stopped) < 0.01f);
        entrance.unlimited = (1ULL << 31) | (1ULL << 14);
        camera_snap(&entrance, 0, approach[position], 448, 1);
        assert(entrance.pos[1] > stopped + 200.0f);
    }
    puts("boss entrance camera stops just beyond the door and permits scripted release");
    const float fight_positions[] = {63160, 64000, 64820};
    for (unsigned position=0;position<sizeof(fight_positions)/sizeof(fight_positions[0]);position++) {
        for (int facing=-1;facing<=1;facing+=2) {
            Camera fight={.tutorial_limits=1};
            camera_snap(&fight,0,fight_positions[position],448,facing);
            assert(fight.zone==2 && fabsf(fight.pos[0]+PLAY_BOSS_CAMERA_DISTANCE)<0.01f);
            assert(fabsf(fight.pos[1]-64000)<0.01f);
            View fight_view;
            camera_view(&fight,&fight_view);
            const float doors[]={63038.898f,64959.098f};
            for(unsigned door=0;door<2;door++) {
                const float depth=(-52.911f-fight.pos[0])*fight_view.forward[0]+
                                  (650-fight.pos[2])*fight_view.forward[2];
                const float horizontal=(doors[door]-fight.pos[1])*fight_view.sx/depth;
                assert(fabsf(horizontal)>0.88f && fabsf(horizontal)<0.92f);
            }
        }
    }
    puts("boss fight keeps both doors inside the viewport across the arena");
    if (argc > 1) {
        Character door;
        char error[256];
        assert(character_load(&door, argv[1], error, sizeof(error)) == 0);
        assert(door.bone_count <= 128);
        float skin[128][12];
        LevelVertex *vertices = malloc(door.vertex_count*sizeof(*vertices));
        assert(vertices);
        const AnimLayer closed = {character_clip(&door, "Gm38_BossDoorOpen"), 0, 0};
        assert(closed.clip >= 0);
        const float model[12] = {1,0,0,0,1,0,0,0,1,-52.911f,63038.898f,448};
        character_pose(&door, NULL, &closed, 1, NULL, 0, 0, skin);
        character_skin(&door, (const float (*)[12])skin, model, NULL, vertices);
        Camera entrance = {.tutorial_limits=1};
        camera_snap(&entrance, 0, 62920, 450, 1);
        View door_view;
        camera_view(&entrance, &door_view);
        float edge = -1e30f, required_center = -1e30f;
        for (uint32_t vertex = 0; vertex < door.vertex_count; vertex++) {
            const float *point = vertices[vertex].pos;
            const float depth = (point[0]-entrance.pos[0])*door_view.forward[0] +
                                (point[2]-entrance.pos[2])*door_view.forward[2];
            const float horizontal = (point[1]-entrance.pos[1])*door_view.sx/depth;
            edge = fmaxf(edge, horizontal);
            required_center = fmaxf(required_center, point[1]-0.99f*depth/door_view.sx);
        }
        printf("door outline %.4f; required camera center %.2f\n", edge, required_center);
        assert(edge > 1.008f && edge < 1.013f);
        Camera fight={.tutorial_limits=1};
        camera_snap(&fight,0,64000,450,1);
        View fight_view;
        camera_view(&fight,&fight_view);
        assert(door.section_count==7);
        for(unsigned section=4;section<=5;section++) {
            const CharSection *lamp=&door.sections[section];
            for(unsigned index=lamp->first;index<lamp->first+lamp->count;index++) {
                const float *point=vertices[door.indices[index]].pos;
                const float depth=(point[0]-fight.pos[0])*fight_view.forward[0]+
                                  (point[2]-fight.pos[2])*fight_view.forward[2];
                for(unsigned side=0;side<2;side++) {
                    const float horizontal=(point[1]+side*(64959.098f-63038.898f)-fight.pos[1])*fight_view.sx/depth;
                    assert(fabsf(horizontal)>0.93f && fabsf(horizontal)<0.995f);
                }
            }
        }
        puts("both complete door-light sections fit near the boss-view edges");
        free(vertices);
        character_free(&door);
    }
    return 0;
}