#ifndef MN9_MATERIAL_FX_H
#define MN9_MATERIAL_FX_H
/* Time-animated level materials, ported from their compiled GLSL and uniform expressions (RefShaderCache-PC-OpenGL.upk,
   the shader map named by each material's GUID). sRGB textures are decoded, maths is linear, output gamma-corrected.

   BATCH_LED, M_MN_A_StepOnBoard00 (additive): diffuse = _E00, +1 = _E01, +2 = base (mask = 1 - alpha).
     e = (0, 1.5, 3) * mask * E00(u + s0, v) * E00(u + s1, -v) * E01(u, v + s2) * E01(u, v + s3)
   BATCH_HOLO, M_Tut_Poster00 (translucent): diffuse = _00, +1 = _01.
     r = rotate(uv - 0.5, 0.5 * Time) + 0.5; e = 2 * T0(uv) + (0.2, 2, 4) * T1(r);
     opacity = saturate((T1(r).r * 0.2 + T0(uv).a) * (2 + sin(Time * 8 pi)) / 2)
   BATCH_FOG, MN_Fogsheet (translucent): diffuse = colour, alpha falloff * Opacity; +1 = noise N (linear).
     x = Time * fogspeed; n = (N(uv + (0.2, -0.5) x) + N(uv * TextureScaleV - (0.2, 0.2) x)) / 2;
     opacity = saturate(((n - 0.5) * fogcontrast + 0.5) * alpha) * |N.V|^Falloff (per-pixel view ray; the second
     layer's view parallax and the depth fade are left out). tint = (fogcontrast, fogspeed, TextureScaleV + 8 Falloff).
   BATCH_ENERGY, M_EGP_A_PipeCell00 (additive): diffuse = (alpha mask * [3] / peak)^(1/2.2), tint = peak^(1/2.2);
     +1 = energy band E, +2 = distortion D. w = uv * (0.5, 1); e = E(w + (-0.2 Time, 0) + D(w + (-Time, 0)).gb);
     emissive = mask * (e * ([3] - a K) + a K), a = 1 - v, K = (0.009645, 0.1335, 0.3204) ~ [3] / 15
     (the Prison's M_Call_Light00 / M_Call_Tube01: [3] = (0.01, 0.5, 1.2) ~ 15 K / 4, D panned along v; Dynatron's
     M_EGP_Generator01: w = uv, e = E(w + (0, 0.5 Time) + D(2 (w + (0, Time))).rg), the flow running up the lamp)
   BATCH_PIPE_GLOW, M_EGP_A_PipeCell14_00 (additive): diffuse = (alpha^4 * blue * 10 [2] [4] / peak)^(1/2.2), tint =
     peak^(1/2.2); +1 = E, +2 = A. emissive = mask * E(uv + (-0.04 Time, 0)) * E(1.5 uv + p) * A(uv (0.5, 1) + p)
     * A(uv (1, 0.1) + p), p = (-0.2 Time, 0). In display space the product of the four sRGB samples is the same
     product of their raw values, so the shaders multiply raw texels.
   BATCH_CHALLENGE_BOX, M_CH_BOX00 (additive): +1 = mask M (sRGB rgb, linear a); diffuse is the same glow with M.g at its
     mean, drawn when the program is missing. a = M.g(R uv + (-0.2 Time, 0)), b = M.g(uv + (-0.5 Time, 0)), R uv =
     (0.0866 u - 0.9962 v, 0.9962 u + 0.0866 v);
     e = (1.25 M.b a + 1.3 M.r b) * (M.b (0, 0.5, 2) + M.r (0, 0.1, 0.3)) + M.a (0, 0.5, 1.2) */
#include <math.h>
#include <stdint.h>

static inline float belt_scroll(float time, uint32_t flags) {
    static const float rates[4] = {0.333f, 0.1f, 0.5f, 0.333f};
    const float rate = flags & (1u << 12) ? ((flags & (1u << 25)) ? -0.25f : 0.25f)
                                         : rates[(flags >> 25) & 3u];
    const float phase = time * rate;
    return phase - floorf(phase);
}

/* BATCH_BELT texture-coordinate transform: u' = m0 u + m1 v + m4, v' = m2 u + m3 v + m5. Rate code 3 rotates about
   (0.5, 0.5) at Time * 5 radians (M_MiB_A_Toge00), with BATCH_BELT_V it is M_EGP_TubeEff00's second layer
   uv (-1, 2) + (0, Periodic(0.3 Time)); the others scroll u (v with BATCH_BELT_V). */
static inline void belt_uv(float time, uint32_t flags, float m[6]) {
    if (((flags >> 25) & 3u) == 3u && (flags & (1u << 30))) {
        const float phase = time * 0.3f;
        m[0] = -1, m[1] = 0, m[2] = 0, m[3] = 2;
        m[4] = 0, m[5] = phase - floorf(phase);
        return;
    }
    if (((flags >> 25) & 3u) == 3u) {
        const float angle = fmodf(time * 5.0f, 6.2831853f), c = cosf(angle), s = sinf(angle);
        m[0] = c, m[1] = -s, m[2] = s, m[3] = c;
        m[4] = 0.5f - 0.5f * c + 0.5f * s;
        m[5] = 0.5f - 0.5f * s - 0.5f * c;
        return;
    }
    m[0] = 1, m[1] = 0, m[2] = 0, m[3] = 1;
    m[4] = belt_scroll(time, flags);
    m[5] = 0;
    if (flags & (1u << 30)) m[5] = m[4], m[4] = 0;  /* BATCH_BELT_V */
}

static inline void lab_material_params(float time, int mode, float out[4]) {
    out[0] = fmodf(time, 5.0f) * .2f;
    out[1] = (float)mode;
    out[2] = mode == 3 ? .25f * (1.3f + sinf(time * 1.5707963f)) :
                        .5f * (1.45f + sinf((time + 1) * 1.5707963f));
    out[3] = 0;
}

/* s = Periodic(Time * rate). */
static inline void led_scroll(float time, float out[4]) {
    const float rate[4] = {0.2f, 0.5f, 0.3f, 0.5f};
    for (int i = 0; i < 4; i++) {
        const float x = time * rate[i];
        out[i] = x - floorf(x);
    }
}

/* Map12_WH08: the basin uses 0.3 + Spe * a * b (instance Spe = 3); the sheets use a * b.
   Both pairs of opacity-mask pans repeat after 20 seconds with wrap sampling. */
static inline void fountain_params(float time, int basin, float out[4]) {
    out[0] = fmodf(time, 20.0f);
    out[1] = basin ? 1.0f : 0.0f;
    out[2] = out[3] = 0.0f;
}

/* cos, sin of the rotation angle; opacity pulse. */
static inline void holo_params(float time, float out[4]) {
    const float angle = fmodf(time * 0.5f, 6.2831853f);
    out[0] = cosf(angle);
    out[1] = sinf(angle);
    out[2] = (2.0f + sinf(fmodf(time * 25.132741f, 6.2831853f))) * 0.5f;
    out[3] = 0.0f;
}

/* x (wrapped at 10, where both pans are whole texture repeats), fogcontrast, TextureScaleV, Falloff. */
static inline void fog_params(const float tint[3], float time, float out[4]) {
    const float falloff = floorf(tint[2] / 8.0f);
    out[0] = fmodf(time * tint[1], 10.0f);
    out[1] = tint[0];
    out[2] = tint[2] - 8.0f * falloff;
    out[3] = falloff;
}

/* Energy pan Periodic(-0.2 Time), distortion pan Periodic(-Time), the batch tint x. tint.y / tint.x = 4 marks the
   Prison's M_Call_Light00 / M_Call_Tube01: distortion pan Periodic(Time) along v, [3] a quarter of PipeCell00's so the
   a K floor is 4/15 of it (out[3] = 1). tint.y / tint.x = 8 marks M_EGP_Generator01 (out[3] = 2): energy pan
   Periodic(0.5 Time), distortion pan Periodic(Time), both along v. */
static inline void energy_params(const float tint[3], float time, float out[4]) {
    const int generator = tint[1] > 6.0f * tint[0], call = !generator && tint[1] > 2.0f * tint[0];
    const float a = generator ? 0.5f * time : -0.2f * time, b = call || generator ? time : -time;
    out[0] = a - floorf(a);
    out[1] = b - floorf(b);
    out[2] = tint[0];
    out[3] = generator ? 2.0f : call ? 1.0f : 0.0f;
}

/* The challenge cubes' two pulses: Periodic(-0.5 Time), Periodic(-0.2 Time). */
static inline void challenge_box_params(float time, float out[4]) {
    const float a = -0.5f * time, b = -0.2f * time;
    out[0] = a - floorf(a);
    out[1] = b - floorf(b);
    out[2] = out[3] = 0.0f;
}

/* Energy pan Periodic(-0.04 Time), pattern pan Periodic(-0.2 Time), the batch tint. */
static inline void pipe_glow_params(const float tint[3], float time, float out[4]) {
    const float a = -0.04f * time, b = -0.2f * time;
    out[0] = a - floorf(a);
    out[1] = b - floorf(b);
    out[2] = tint[0];
    out[3] = 0.0f;
}

#endif
