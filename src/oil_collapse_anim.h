#ifndef MN9_OIL_COLLAPSE_ANIM_H
#define MN9_OIL_COLLAPSE_ANIM_H

/* Gm16_Collapse, 29 uniformly spaced rigid-bone keys over 1 s. The cooked track is converted to
   world pivot deltas and active XYZW rotations for Model02 (Model05's mesh with native yaw and bind removed). */
static const struct { float delta[3], q[4]; } gm16_collapse_keys[] = {
    {{0, 0, 0},                         {0, 0, .707107f, -.707107f}},
    {{.136731f, -.580142f, 1.624340f},   {.002713f, -.000815f, .706394f, -.707813f}},
    {{.548577f, -2.099512f, 6.025290f},  {.010051f, -.003004f, .704465f, -.709662f}},
    {{1.282760f, -4.272164f, 12.680400f}, {.021188f, -.006281f, .701533f, -.712294f}},
    {{2.422712f, -6.823697f, 21.231312f}, {.035480f, -.010411f, .697764f, -.715373f}},
    {{4.057524f, -9.527903f, 31.427546f}, {.052561f, -.015241f, .693247f, -.718619f}},
    {{6.285088f, -12.156001f, 43.050179f}, {.072164f, -.020649f, .688045f, -.721776f}},
    {{9.203606f, -14.506965f, 55.928646f}, {.094007f, -.026514f, .682223f, -.724591f}},
    {{12.904191f, -16.377085f, 69.896141f}, {.117860f, -.032735f, .675830f, -.726837f}},
    {{17.462231f, -17.591000f, 84.796677f}, {.143595f, -.039248f, .668885f, -.728308f}},
    {{22.952334f, -17.965956f, 100.457870f}, {.171055f, -.045981f, .661414f, -.728805f}},
    {{29.443296f, -17.329639f, 116.712517f}, {.200076f, -.052871f, .653443f, -.728139f}},
    {{36.981823f, -15.536684f, 133.378830f}, {.230530f, -.059867f, .644984f, -.726132f}},
    {{45.610073f, -12.440922f, 150.254990f}, {.262283f, -.066921f, .636050f, -.722613f}},
    {{55.354103f, -7.925985f, 167.129440f}, {.295184f, -.073986f, .626654f, -.717424f}},
    {{63.416573f, -1.886109f, 166.740753f}, {.329068f, -.081017f, .616814f, -.710416f}},
    {{67.549980f, 5.757692f, 135.230179f}, {.363792f, -.087979f, .606536f, -.701448f}},
    {{68.582253f, 15.054609f, 77.452560f}, {.399208f, -.094836f, .595826f, -.690384f}},
    {{67.326447f, 26.032442f, -1.747778f}, {.435154f, -.101556f, .584691f, -.677099f}},
    {{64.580742f, 38.678406f, -97.534134f}, {.471452f, -.108106f, .573141f, -.661480f}},
    {{61.128464f, 52.954090f, -205.073990f}, {.507913f, -.114453f, .561185f, -.643425f}},
    {{57.738407f, 68.774689f, -319.535065f}, {.544332f, -.120566f, .548837f, -.622852f}},
    {{55.160145f, 86.028725f, -436.101044f}, {.580504f, -.126416f, .536111f, -.599682f}},
    {{54.150387f, 104.554787f, -549.911804f}, {.616240f, -.131981f, .523011f, -.573837f}},
    {{55.413368f, 124.163383f, -656.109131f}, {.651336f, -.137230f, .509529f, -.545261f}},
    {{59.700184f, 144.616455f, -749.817505f}, {.685580f, -.142134f, .495659f, -.513907f}},
    {{67.700691f, 165.656113f, -826.142517f}, {.718768f, -.146668f, .481394f, -.479709f}},
    {{80.154236f, 186.990204f, -880.174744f}, {.750708f, -.150799f, .466731f, -.442561f}},
    {{97.845306f, 208.375061f, -907.035217f}, {.781237f, -.154581f, .451633f, -.402245f}},
};

static inline void gm16_aviator_pose(LevelMoverState *s, float t) {
    const int last = sizeof(gm16_collapse_keys) / sizeof(*gm16_collapse_keys) - 1;
    const float frame = fminf(1, fmaxf(0, t)) * last;
    const int a = (int)frame, b = a < last ? a + 1 : a;
    const float u = frame - a;
    float q[4], len = 0;
    for (int k = 0; k < 4; k++) {
        q[k] = gm16_collapse_keys[a].q[k] + u * (gm16_collapse_keys[b].q[k] - gm16_collapse_keys[a].q[k]);
        len += q[k] * q[k];
    }
    const float inv = 1 / sqrtf(len), x = q[0] * inv, y = q[1] * inv, z = q[2] * inv, w = q[3] * inv;
    const float rotation[9] = {1 - 2 * (y*y + z*z), 2 * (x*y + w*z), 2 * (x*z - w*y),
                               2 * (x*y - w*z), 1 - 2 * (x*x + z*z), 2 * (y*z + w*x),
                               2 * (x*z + w*y), 2 * (y*z - w*x), 1 - 2 * (x*x + y*y)};
    s->use_rotation = 1;
    memcpy(s->rotation, rotation, sizeof(rotation));
    /* The mover rotates around the actor; the mesh's animation rotates 400 units above it. */
    const float pivot[3] = {0, 0, 400}, shake[3] = {-10, 10, 0};
    for (int k = 0; k < 3; k++) {
        const float delta = gm16_collapse_keys[a].delta[k] + u * (gm16_collapse_keys[b].delta[k] - gm16_collapse_keys[a].delta[k]);
        s->offset[k] = shake[k] + delta + pivot[k] - 400 * rotation[6 + k];
    }
}

#endif
