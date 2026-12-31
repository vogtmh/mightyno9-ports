#ifndef MN9_SKY_H
#define MN9_SKY_H
/* M_MN_Sky00_RaT_INST, ported from its compiled GLSL and uniform expressions (RefShaderCache-PC-OpenGL.upk):
   clouds a = Sky_Ps4(uv * (2,1) + pan0), b = (uv * (2,1) + pan1), c = (uv * (-3,1) + pan2);
   m = (b.bg / 2 + a.rg) / 2; cloud = saturate(m.x * (1 + c.r)); haze = m.y * (1 + c.b);
   colour = lerp(lerp(gradient, CloudColor 1.0, cloud), FogColor 0.2873, haze), in linear space. */
#include <math.h>

#define SKY_SPEED 0.3f /* MIC ScalarParameter Speed */

/* U offsets of the three cloud samples: Periodic(Time * rate). */
static inline void sky_scroll(float time, float out[3]) {
    const float rate[3] = {4.0f * SKY_SPEED * -0.003f, 4.0f * SKY_SPEED * -0.005f, SKY_SPEED * -0.002f};
    for (int i = 0; i < 3; i++) {
        const float x = time * rate[i];
        out[i] = x - floorf(x);
    }
}

/* M_MN_Sky01 (Military Base), from its compiled GLSL and uniform expressions: the greyscale T_MN_Sky00_01 sampled at
   c1 = uv * (2,1) + (s0,0), c2 = uv * (2,1) + (s1,0), c3 = uv * (-3,1) + (s2,0) gives r = saturate((c2 * 0.5 + c1)
   * 0.5 * (1 + c3)); the exported table (BATCH_SKY_LUT) holds the display colour at (r, v). MIC Speed 0.5.
   The compiled panner of c2 (-0.005) drifts against the other two, but in the reference video every cloud layer moves
   the same way at about c2's speed (PORT CHOICE: c2 scrolls with them). */
#define SKY01_SPEED 0.5f

static inline void sky01_scroll(float time, float out[3]) {
    const float rate[3] = {4.0f * SKY01_SPEED * 0.003f, 4.0f * SKY01_SPEED * 0.005f, SKY01_SPEED * -0.002f};
    for (int i = 0; i < 3; i++) {
        const float x = time * rate[i];
        out[i] = x - floorf(x);
    }
}

/* The sky shader has no sun; the Military Base video shows an overexposed pale yellow disc whose blurred edge turns
   into an orange glow, fixed on screen (infinitely far) in the upper part of the windows: straight ahead (+X), 1.3
   degrees above the gameplay camera's -3 degree view centre. Disc edge at 35..45% of SKY01_SUN_RADIUS (2.1..2.7 degrees),
   glow fading out at it. PORT CHOICE matched on reference-videos/forms/clip_314710_20261005_195938.mp4. */
#define SKY01_SUN_ELEVATION (-1.7f * 3.14159265f / 180.0f)
#define SKY01_SUN_RADIUS (6.0f * 3.14159265f / 180.0f)
/* Display colours of the disc's core and edge glow, after the stage's grading (the runtime inverts that for them). */
#define SKY01_SUN_CORE 1.0f, 0.93f, 0.6f
#define SKY01_SUN_GLOW 1.0f, 0.58f, 0.1f

/* xyz = unit direction to the sun, w = 1 / radius (chord length ~ angle). */
static inline void sky01_sun(float out[4]) {
    out[0] = cosf(SKY01_SUN_ELEVATION);
    out[1] = 0.0f;
    out[2] = sinf(SKY01_SUN_ELEVATION);
    out[3] = 1.0f / SKY01_SUN_RADIUS;
}

#endif
