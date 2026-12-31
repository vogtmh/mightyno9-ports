/* The Vita's runtime-compiled Cg shaders (and vita2d's texture programs) as GLSL ES 3.00 bodies; src/port/gxm_gl.c
   adds the version, precision, uFlipY/FINISH and fragColor prelude. Samplers are named tN for texture unit N.
   Half-precision Cg maths is mediump here, float coordinates stay highp. */
#include "shaders_vita.h"
#include "hud_aurora_shader.h"
#if defined(MN9_PORT) && defined(__APPLE__)
#include "ray_wave_probe.h"
#endif

#include <stdio.h>

#define VARYINGS_LIT "in highp vec2 vTexcoord;\nin highp vec2 vLightcoord;\n"

static const char TEXTURE_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "uniform mat4 wvp;\n"
    "out vec2 vTexcoord;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    FINISH;\n"
    "}\n";

static const char TEXTURE_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "void main() { fragColor = texture(t0, vTexcoord); }\n";

static const char TEXTURE_TINT_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform vec4 uTintColor;\n"
    "void main() { fragColor = texture(t0, vTexcoord) * uTintColor; }\n";

static const char LIT_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec2 aLightcoord;\n"
    "uniform mat4 wvp;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vLightcoord;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "    FINISH;\n"
    "}\n";

static const char BELT_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec2 aLightcoord;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uUv;\n"
    "uniform vec2 uUvOffset;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vLightcoord;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = vec2(dot(aTexcoord, uUv.xy), dot(aTexcoord, uUv.zw)) + uUvOffset;\n"
    "    vLightcoord = aLightcoord;\n"
    "    FINISH;\n"
    "}\n";

/* Alpha = bloom emission mask (see shaders_vita.c). */
#define EMISSION_SHARE(E, O) "saturate(max(" E ".r, max(" E ".g, " E ".b)) / max(max(" O ".r, max(" O ".g, " O ".b)), 0.004))"

static const char LIT_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform vec4 uTint;\n"
    "void main() { fragColor = vec4(texture(t0, vTexcoord).rgb * texture(t1, vLightcoord).rgb * uTint.rgb, uTint.a); }\n";

static const char LIT_MASKED_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform vec4 uTint;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    if (c.a < 0.5) discard;\n"
    "    fragColor = vec4(c.rgb * texture(t1, vLightcoord).rgb * uTint.rgb, uTint.a);\n"
    "}\n";

/* Pairs with texture_v (position + one texcoord). */
static const char TINT_MASKED_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform vec4 uTint;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    if (c.a < 0.5) discard;\n"
    "    fragColor = c * uTint;\n"
    "}\n";

static const char PARTICLE_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aColor;\n"
    "uniform mat4 wvp;\n"
    "out vec2 vTexcoord;\n"
    "out vec4 vColor;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vColor = aColor;\n"
    "    FINISH;\n"
    "}\n";

/* Premultiplied texture and vertex colour; rgb scaled back up from the 0..4 vertex colour range. */
static const char PARTICLE_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "uniform sampler2D t0;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    fragColor = vec4(c.rgb * vColor.rgb * 4.0, c.a * vColor.a);\n"
    "}\n";

static const char FX_FIRE_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "uniform sampler2D t0;\n"
    "uniform vec4 uCoverage;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    fragColor = vec4(saturate(c.rgb * vColor.rgb * 4.0), c.a * vColor.a) * uCoverage.x;\n"
    "}\n";

#define SUN_SIGNATURE                \
    VARYINGS_LIT                     \
    "in highp vec2 vShadow;\n"       \
    "in float vNdl;\n"               \
    "uniform sampler2D t0;\n"        \
    "uniform sampler2D t1;\n"        \
    "uniform sampler2D t2;\n"        \
    "uniform vec4 uTint;\n"          \
    "uniform vec4 uSun;\n"           \
    "uniform vec4 uDecode;\n"

/* Display-space lightmap to linear (gamma 2 approximation), plus sun * N.L * engine SDF decode (uDecode.w = shadowed). */
#define SUN_LIGHT                                                                                             \
    "    float s = saturate((texture(t2, vShadow).r + uDecode.x) * uDecode.y);\n"                             \
    "    s = mix(1.0, s * s, uDecode.w);\n"                                                                   \
    "    vec3 m = texture(t1, vLightcoord).rgb * uTint.rgb;\n"                                                \
    "    vec3 l = m * m + uSun.rgb * (vNdl * s);\n"

static const char SUN_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec2 aLightcoord;\n"
    "in vec4 aSun;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uUv;\n"
    "uniform vec2 uUvOffset;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vLightcoord;\n"
    "out vec2 vShadow;\n"
    "out float vNdl;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = vec2(dot(aTexcoord, uUv.xy), dot(aTexcoord, uUv.zw)) + uUvOffset;\n"
    "    vLightcoord = aLightcoord;\n"
    "    vShadow = aSun.xy;\n"
    "    vNdl = aSun.z;\n"
    "    FINISH;\n"
    "}\n";

static const char SUN_F[] =
    SUN_SIGNATURE
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    SUN_LIGHT
    "    fragColor = vec4(c.rgb * sqrt(l), 0.0);\n"
    "}\n";

static const char SUN_MASKED_F[] =
    SUN_SIGNATURE
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    if (c.a < 0.5) discard;\n"
    SUN_LIGHT
    "    fragColor = vec4(c.rgb * sqrt(l), 0.0);\n"
    "}\n";

static const char SUN_EMISSIVE_F[] =
    SUN_SIGNATURE
    "uniform sampler2D t3;\n"
    "uniform vec4 uEmissive;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    SUN_LIGHT
    "    vec3 e = texture(t3, vTexcoord).rgb * uEmissive.rgb, o = c.rgb * sqrt(l) + e;\n"
    "    fragColor = vec4(o, " EMISSION_SHARE("e", "o") ");\n"
    "}\n";

static const char LIT_EMISSIVE_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform vec4 uTint;\n"
    "uniform vec4 uEmissive;\n"
    "void main() {\n"
    "    vec3 e = texture(t2, vTexcoord).rgb * uEmissive.rgb;\n"
    "    vec3 o = texture(t0, vTexcoord).rgb * texture(t1, vLightcoord).rgb * uTint.rgb + e;\n"
    "    fragColor = vec4(o, max(uTint.a, " EMISSION_SHARE("e", "o") "));\n"
    "}\n";

static const char LIT_FOG_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform vec4 uTint;\n"
    "uniform vec4 uFog;\n"
    "void main() {\n"
    "    vec3 c = texture(t0, vTexcoord).rgb * texture(t1, vLightcoord).rgb * uTint.rgb;\n"
    "    fragColor = vec4(sqrt(c * c * uFog.a + uFog.rgb), uTint.a);\n"
    "}\n";

/* SPOT_V passes a perspective-correct camera-to-surface ray when uOrigin is the eye. */
static const char COLO_FOG_F[] =
    VARYINGS_LIT
    "in highp vec3 vWorld;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform vec4 uGlow;\n"
    "uniform vec4 uTint;\n"
    "uniform vec4 uFog;\n"
    "uniform highp vec4 uRay;\n"
    "void main() {\n"
    "    highp float distance = length(vWorld), h = uRay.y * vWorld.z;\n"
    "    highp float shape = abs(h) < 0.0001 ? 1.0 : (1.0 - exp2(-h)) / h;\n"
    "    highp float travel = distance < uRay.w ? 0.0 : max(distance - uRay.z, 0.0);\n"
    "    float amount = min(1.0 - exp2(-uRay.x * shape * travel), uFog.a);\n"
    "    if (uTint.a < 0.0) {\n"
    "        highp vec3 reflection = texture(t1, vTexcoord).rgb * 2.0 - 1.0;\n"
    "        highp vec3 view = -vWorld / max(distance, 1e-10);\n"
    "        highp float specular = pow(clamp(dot(reflection, view), 0.0, 1.0), 15.0);\n"
    "        highp vec3 lin = pow(max(texture(t0, vTexcoord).rgb, 0.0), vec3(2.2)) + uTint.rgb * specular;\n"
    "        if (uFog.a > 0.0) lin = mix(lin, uFog.rgb, amount);\n"
    "        fragColor = vec4(pow(max(lin, 0.0), vec3(1.0 / 2.2)), 0.0);\n"
    "        return;\n"
    "    }\n"
    "    vec3 c = texture(t0, vTexcoord).rgb * texture(t1, vLightcoord).rgb * uTint.rgb;\n"
    "    if (uGlow.a > 0.0) {\n"
    "        vec3 e = texture(t2, vTexcoord).rgb * uGlow.rgb;\n"
    "        vec3 lit = pow(c, vec3(2.2)) + pow(e, vec3(2.2));\n"
    "        vec3 outColor = pow(mix(lit, uFog.rgb, amount), vec3(1.0 / 2.2));\n"
    "        fragColor = vec4(outColor, " EMISSION_SHARE("e", "outColor") ");\n"
    "        return;\n"
    "    }\n"
    "    fragColor = vec4(sqrt(mix(c * c, uFog.rgb, amount)), uTint.a);\n"
    "}\n";

static const char COLO_WALL_F[] =
    VARYINGS_LIT
    "in highp vec3 vWorld;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform vec4 uGlow;\n"
    "uniform vec4 uTint;\n"
    "uniform vec4 uFog;\n"
    "uniform highp vec4 uRay;\n"
    "vec3 toLinear(vec3 x) { return x * x * ((x * -0.2139 + 0.5808) * x + 0.6192); }\n"
    "void main() {\n"
    "    highp float h = uRay.y * vWorld.z;\n"
    "    highp float shape = (h * 0.0555 - 0.2402) * h + 0.6931;\n"
    "    highp float travel = max(length(vWorld) - uRay.z, 0.0) * uRay.x;\n"
    "    float amount = min(1.0 - exp2(-travel * shape), uFog.a);\n"
    "    vec3 c = texture(t0, vTexcoord).rgb * texture(t1, vLightcoord).rgb * uTint.rgb;\n"
    "    vec3 e = texture(t2, vTexcoord).rgb * uGlow.rgb;\n"
    "    vec3 s = sqrt(mix(toLinear(c) + toLinear(e), uFog.rgb, amount));\n"
    "    vec3 o = s * ((s * 0.0995 - 0.2621) * s + 1.1603) + 0.0086;\n"
    "    fragColor = vec4(o, " EMISSION_SHARE("e", "o") ");\n"
    "}\n";

#define LIT_GLOW_HEAD(MORE)                                                             \
    VARYINGS_LIT                                                                        \
    "uniform sampler2D t0;\n"                                                           \
    "uniform sampler2D t1;\n"                                                           \
    "uniform sampler2D t2;\n"                                                           \
    "uniform vec4 uTint;\n"                                                             \
    "uniform vec4 uGlow0;\n" MORE                                                       \
    "void main() {\n"                                                                   \
    "    vec3 c = texture(t0, vTexcoord).rgb * texture(t1, vLightcoord).rgb * uTint.rgb;\n" \
    "    vec4 e = texture(t2, vTexcoord) * uGlow0;\n"
#define LIT_GLOW_FOG_ARG "uniform vec4 uFog;\n"
#define LIT_GLOW_TWO_ARG "uniform sampler2D t3;\nuniform vec4 uGlow1;\n"
#define LIT_GLOW_TWO "    e += texture(t3, vTexcoord) * uGlow1;\n"
#define LIT_GLOW_FOG "    c = sqrt(c * c * uFog.a + uFog.rgb);\n"
#define LIT_GLOW_OUT "    fragColor = vec4(c + e.rgb, clamp(uTint.a + e.a, 0.0, 1.0));\n}\n"
static const char LIT_GLOW1_F[] = LIT_GLOW_HEAD("") LIT_GLOW_OUT;
static const char LIT_GLOW2_F[] = LIT_GLOW_HEAD(LIT_GLOW_TWO_ARG) LIT_GLOW_TWO LIT_GLOW_OUT;
static const char LIT_GLOW1_FOG_F[] = LIT_GLOW_HEAD(LIT_GLOW_FOG_ARG) LIT_GLOW_FOG LIT_GLOW_OUT;
static const char LIT_GLOW2_FOG_F[] =
    LIT_GLOW_HEAD(LIT_GLOW_FOG_ARG LIT_GLOW_TWO_ARG) LIT_GLOW_TWO LIT_GLOW_FOG LIT_GLOW_OUT;

static const char LIT_FOG_MASKED_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform vec4 uTint;\n"
    "uniform vec4 uFog;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    if (c.a < 0.5) discard;\n"
    "    c.rgb *= texture(t1, vLightcoord).rgb * uTint.rgb;\n"
    "    fragColor = vec4(sqrt(c.rgb * c.rgb * uFog.a + uFog.rgb), uTint.a);\n"
    "}\n";

static const char LIT_FOG_EMISSIVE_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform vec4 uTint;\n"
    "uniform vec4 uEmissive;\n"
    "uniform vec4 uFog;\n"
    "void main() {\n"
    "    vec3 e = texture(t2, vTexcoord).rgb * uEmissive.rgb;\n"
    "    vec3 o = texture(t0, vTexcoord).rgb * texture(t1, vLightcoord).rgb * uTint.rgb + e;\n"
    "    fragColor = vec4(sqrt(o * o * uFog.a + uFog.rgb), max(uTint.a, " EMISSION_SHARE("e", "o") "));\n"
    "}\n";

/* Painted roof (M_Tut_Bill00_01). */
static const char ROOF_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec2 aLightcoord;\n"
    "in vec4 aSun;\n"
    "in vec3 aTangent;\n"
    "in vec3 aBitangent;\n"
    "in vec3 aNormal;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uCamera;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vLightcoord;\n"
    "out vec2 vShadow;\n"
    "out vec3 vT;\n"
    "out vec3 vB;\n"
    "out vec3 vN;\n"
    "out vec3 vEye;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "    vShadow = aSun.xy;\n"
    "    vT = aTangent;\n"
    "    vB = aBitangent;\n"
    "    vN = aNormal;\n"
    "    vec3 view = uCamera.xyz - aPosition;\n"
    "    vEye = vec3(dot(view, aTangent), dot(view, aBitangent), dot(view, aNormal));\n"
    "    FINISH;\n"
    "}\n";

static const char ROOF_F[] =
    VARYINGS_LIT
    "in highp vec2 vShadow;\n"
    "in highp vec3 vT;\n"
    "in highp vec3 vB;\n"
    "in highp vec3 vN;\n"
    "in highp vec3 vEye;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform sampler2D t3;\n"
    "uniform sampler2D t4;\n"
    "uniform sampler2D t5;\n"
    "uniform sampler2D t6;\n"
    "uniform sampler2D t7;\n"
    "uniform highp vec4 uAverage;\n"
    "uniform highp vec4 uDirectional;\n"
    "uniform highp vec4 uDecode;\n"
    "uniform highp vec4 uSun;\n"
    "highp vec3 weights(highp vec3 v) {\n"
    "    highp vec3 w = saturate(vec3(dot(v, vec3(0.0, 0.816497, 0.577350)), dot(v, vec3(-0.707107, -0.408248, 0.577350)),\n"
    "                                 dot(v, vec3(0.707107, -0.408248, 0.577350))));\n"
    "    return w * w;\n"
    "}\n"
    "vec3 srgb(vec3 c) { return c * c; }\n"
    "void main() {\n"
    "    highp vec3 n = normalize(vN);\n"
    "    highp vec3 t = normalize(vT - n * dot(vT, n));\n"
    "    highp vec3 c = cross(n, t);\n"
    "    highp vec3 b = normalize(c) * (dot(c, vB) < 0.0 ? -1.0 : 1.0);\n"
    "    highp vec3 v = normalize(texture(t2, vTexcoord).rgb * 2.0 - 1.0);\n"
    "    vec3 average = srgb(texture(t5, vLightcoord).rgb) * uAverage.rgb;\n"
    "    vec3 directional = srgb(texture(t6, vLightcoord).rgb) * uDirectional.rgb;\n"
    "    vec3 light = average * dot(directional, weights(v));\n"
    "    highp vec3 world = normalize(t * v.x + b * v.y + n * v.z);\n"
    "    float s = saturate((texture(t7, vShadow).r + uDecode.x) * uDecode.y);\n"
    "    s *= s;\n"
    "    light += uSun.rgb * (s * max(dot(world, vec3(-0.82091216, 0.25677663, 0.51006763)), 0.0));\n"
    "    vec3 base = mix(srgb(texture(t0, vTexcoord).rgb), vec3(0.2, 0.04, 0.0), srgb(texture(t1, vTexcoord).rgb));\n"
    "    highp vec3 e = normalize(vEye);\n"
    "    highp vec3 r = 2.0 * dot(v, e) * v - e;\n"
    "    base = mix(base, srgb(texture(t3, r.xy).rgb), srgb(texture(t4, vTexcoord).rgb) * 0.25);\n"
    "    vec3 result = base * light + 0.1 * average * dot(directional, weights(r));\n"
    "    fragColor = vec4(sqrt(max(result, 0.0)), 0.0);\n"
    "}\n";

/* Particle materials (particles.h FX_MAT_*): vertex colours 0..4 (FX_COLOR_RANGE), not premultiplied. */
static const char FX_FLAME_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aColor;\n"
    "in vec4 aColor2;\n"
    "uniform mat4 wvp;\n"
    "out vec2 vTexcoord;\n"
    "out vec4 vColor;\n"
    "out vec4 vColor2;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vColor = aColor;\n"
    "    vColor2 = aColor2;\n"
    "    FINISH;\n"
    "}\n";

static const char FX_FLAME_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "in vec4 vColor2;\n"
    "uniform sampler2D t0;\n"
    "uniform vec4 uCoverage;\n"
    "void main() {\n"
    "    vec4 x = texture(t0, vTexcoord);\n"
    "    float a = (x.a * vColor.a - 0.3333) * uCoverage.y;\n"
    "    if (a <= 0.0) discard;\n"
    "    a = min(a, 1.0);\n"
    "    fragColor = vec4(sqrt((x.rgb * x.rgb * vColor.rgb + vColor2.rgb) * 4.0) * a, a * uCoverage.x);\n"
    "}\n";

static const char FX_BEAM_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "in vec4 vColor2;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform highp vec4 uBeam;\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord;\n"
    "    vec4 color = vColor;\n"
    "    if (uBeam.y > 8.5) {\n"
    "        if (4.0 * texture(t0, uv).r * color.a < 1.0 / 3.0) discard;\n"
    "        fragColor = vec4(pow(max(color.rgb * 4.0, 0.0), vec3(1.0 / 2.2)), 1.0);\n"
    "        return;\n"
    "    }\n"
    "    if (uBeam.y > 7.5) {\n"
    "        highp vec2 centered = uv - 0.5;\n"
    "        highp vec2 rotated = vec2(dot(vec2(0.995004, -0.099833), centered),\n"
    "                                 dot(vec2(0.099833, 0.995004), centered)) + 0.5;\n"
    "        float shape = pow(max(texture(t0, uv).r, 0.0), 2.2);\n"
    "        float detail = pow(max(texture(t1, uv * 3.0).r * texture(t1, uv).r, 0.0), 2.2);\n"
    "        float shifted = pow(max(texture(t0, rotated).r, 0.0), 2.2);\n"
    "        float light = shape * color.a >= detail ? ceil((shifted + detail) * shape * 150.0) / 60.0 : 0.0;\n"
    "        fragColor = vec4(pow(max(color.rgb * 1.6 * light, 0.0), vec3(1.0 / 2.2)) * uBeam.x, 0.0);\n"
    "        return;\n"
    "    }\n"
    "    if (uBeam.y > 6.5) {\n"
    "        vec4 t = texture(t0, uv);\n"
    "        float a = saturate((t.r * color.a - 0.1) * 30.0);\n"
    "        if (a <= 0.0) discard;\n"
    "        fragColor = vec4(sqrt(saturate(color.rgb * 8.0 * t.g)) * a, a);\n"
    "        return;\n"
    "    }\n"
    "    if (uBeam.y > 5.5) {\n"
    "        float m = pow(max(texture(t0, uv).r, 0.0001), 2.2) * color.a;\n"
    "        fragColor = vec4(color.rgb * 4.0 * (m < 0.3333 ? m * 1.2 : 1.0) + saturate(m * 3.0 - 1.0) * 0.35, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    if (uBeam.y > 3.5) {\n"
    "        bool burst = uBeam.y > 4.5;\n"
    "        highp vec2 first = burst ? uv * vec2(0.4, 1.0) + uBeam.x * vec2(0.1, 0.0) : uv + uBeam.x * vec2(-0.3, 0.1);\n"
    "        highp vec2 second = uv + uBeam.x * (burst ? vec2(0.0, 0.1) : vec2(0.1, -0.2));\n"
    "        float patternAlpha = texture(t0, first).r * texture(t0, second).r;\n"
    "        float alpha = saturate((burst ? patternAlpha + 0.2 : patternAlpha * 0.1) * color.a);\n"
    "        fragColor = vec4(color.rgb * 4.0 * alpha, alpha);\n"
    "        return;\n"
    "    }\n"
    "    if (uBeam.y > 2.5) {\n"
    "        vec4 first = pow(max(texture(t0, uv * 24.0 + uBeam.x * vec2(0.5, 0.5)), 0.0001), vec4(2.2));\n"
    "        vec4 second = pow(max(texture(t0, uv * 18.0 + uBeam.x * vec2(0.1, 0.5)), 0.0001), vec4(2.2));\n"
    "        float alpha = second.b * pow(max(texture(t0, uv * vec2(8.0, 10.0) + uBeam.x * vec2(0.3, 1.0)).r, 0.0001), 2.2)"
    " * color.a;\n"
    "        fragColor = vec4(sqrt(max(color.rgb * 4.0 * first.g * second.g * alpha, 0.0)), 0.0);\n"
    "        return;\n"
    "    }\n"
    "    highp vec2 at = vec2(uv.x, uv.y * uBeam.y + uBeam.x);\n"
    "    if (uBeam.y < 1.5) {\n"
    "        float light = pow(max(texture(t0, at).r, 0.0), 2.2) * color.a;\n"
    "        fragColor = vec4(pow(max(color.rgb * color.rgb * 32.0 * light, 0.0), vec3(1.0 / 2.2)), 0.0);\n"
    "        return;\n"
    "    }\n"
    "    float opacity = texture(t0, at).r * texture(t1, uv).r;\n"
    "    float alpha = saturate(pow(max(opacity, 0.0001), 2.2) * color.a);\n"
    "    fragColor = vec4(sqrt(max(color.rgb * 4.0, 0.0)) * alpha, alpha);\n"
    "}\n";

/* bs20_ShockWave_m, FLocalVertexFactory base pass (2600ebb1…). The two masks are stored in linear red.
   The original scene fog and separate distortion pass are not part of this particle program. */
static const char FX_RAY_WAVE_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "in vec4 vColor2;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform highp vec4 uWave;\n"
    "vec2 turn(vec2 p) {\n"
    "    p -= 0.5;\n"
    "    return vec2(0.000796 * p.x - p.y, p.x + 0.000796 * p.y) + 0.5;\n"
    "}\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord;\n"
    "    float lamp = texture(t0, uv * vec2(1.0, 0.7) + vec2(0.2, 0.1)).r;\n"
    "    float field = lamp * (texture(t1, turn(vec2(2.0 * uv.x, uv.y + 0.5 * uWave.x))).r\n"
    "                        + texture(t1, turn(vec2(3.0 * uv.x, uv.y + uWave.x))).r);\n"
    "    float a = clamp(field + 0.4 * lamp * vColor.a, 0.0, 1.0);\n"
    "    vec3 eye = vColor2.rgb * 2.0 - 1.0;\n"
    "    float facing = max(0.0, eye.z * inversesqrt(max(dot(eye, eye), 0.00001)));\n"
    "    vec3 particle = vColor.rgb * 8.0;\n"
    "    vec3 dynamicColor = vec3(1.0, vColor2.a, 0.0);\n"
    "    vec3 color = field < 0.5 ? particle : mix(particle, dynamicColor, field > 0.5 ? facing : 1.0);\n"
    "    fragColor = vec4(pow(color, vec3(1.0 / 2.2)) * a, a);\n"
    "}\n";

#if defined(MN9_PORT) && defined(__APPLE__)
#define WAVE_GLSL_STR_(x) #x
#define WAVE_GLSL_STR(x) WAVE_GLSL_STR_(x)
/* Diagnostic replacement for the stock mask samples only; keep the authored response below in sync. */
static const char FX_RAY_WAVE_BAKED_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "in vec4 vColor2;\n"
    "uniform sampler2D t0;\n"
    "uniform highp vec4 uWave;\n"
    "void main() {\n"
    "    const int phases = " WAVE_GLSL_STR(RAY_WAVE_PROBE_PHASES) ";\n"
    "    const int columns = " WAVE_GLSL_STR(RAY_WAVE_PROBE_COLUMNS) ";\n"
    "    const ivec2 pitch = ivec2(" WAVE_GLSL_STR(RAY_WAVE_PROBE_TILE_WIDTH) ", "
                                        WAVE_GLSL_STR(RAY_WAVE_PROBE_TILE_HEIGHT) ");\n"
    "    int frame = int(floor(fract(uWave.x * 0.5) * float(phases) + 0.5)) % phases;\n"
    "    ivec2 tile = ivec2(frame % columns, frame / columns);\n"
    "    highp vec2 pixel = vec2(tile * pitch) + 1.5 + clamp(vTexcoord, 0.0, 1.0) * vec2(pitch - ivec2(3));\n"
    "    vec2 masks = texture(t0, pixel / float(" WAVE_GLSL_STR(RAY_WAVE_PROBE_ATLAS_SIZE) ")).rg;\n"
    "    float lamp = masks.r;\n"
    "    float field = masks.g * 2.0;\n"
    "    float a = clamp(field + 0.4 * lamp * vColor.a, 0.0, 1.0);\n"
    "    vec3 eye = vColor2.rgb * 2.0 - 1.0;\n"
    "    float facing = max(0.0, eye.z * inversesqrt(max(dot(eye, eye), 0.00001)));\n"
    "    vec3 particle = vColor.rgb * 8.0;\n"
    "    vec3 dynamicColor = vec3(1.0, vColor2.a, 0.0);\n"
    "    vec3 color = field < 0.5 ? particle : mix(particle, dynamicColor, field > 0.5 ? facing : 1.0);\n"
    "    fragColor = vec4(pow(color, vec3(1.0 / 2.2)) * a, a);\n"
    "}\n";
#undef WAVE_GLSL_STR
#undef WAVE_GLSL_STR_

const SceGxmProgram *mn9_ray_wave_baked_fragment(void) {
    static const SceGxmProgram program = {"fx_ray_wave_baked_f", FX_RAY_WAVE_BAKED_F, 1};
    return &program;
}
#endif

/* Convergence Radiation: aRow0..2 is the particle's mesh-to-world matrix, one instance per particle. */
#define BEAM_INSTANCE_V \
    "in vec4 aRow0;\n" \
    "in vec4 aRow1;\n" \
    "in vec4 aRow2;\n" \
    "in vec4 aColor;\n" \
    "uniform mat4 wvp;\n" \
    "vec3 beam_world(vec3 p) {\n" \
    "    vec4 q = vec4(p, 1.0);\n" \
    "    return vec3(dot(aRow0, q), dot(aRow1, q), dot(aRow2, q));\n" \
    "}\n"
/* The eye in the vertex tangent frame, as pack_tangent_eye. The particles scale uniformly, so the transpose turns a
   world direction into mesh space. */
static const char BEAM_BOX_V[] =
    "in vec3 aPosition;\n"
    "in vec4 aTangent;\n"
    "in vec4 aNormal;\n"
    "in vec4 aColor2;\n"
    BEAM_INSTANCE_V
    "uniform vec4 uBeamEye;\n"
    "out vec3 vEye;\n"
    "out vec3 vBase;\n"
    "out vec3 vRim;\n"
    "void main() {\n"
    "    vec3 world = beam_world(aPosition);\n"
    "    vec3 to = (uBeamEye.xyz - world) * 0.001;\n"
    "    vec3 eye = aRow0.xyz * to.x + aRow1.xyz * to.y + aRow2.xyz * to.z;\n"
    "    vec3 n = aNormal.xyz * 2.0 - 1.0, t = aTangent.xyz * 2.0 - 1.0;\n"
    "    float side = aNormal.w * 2.0 - 1.0;\n"
    "    vec3 b = side * cross(n, t);\n"
    "    t = side * cross(b, n);\n"
    "    vEye = vec3(dot(eye, t), dot(eye, b), dot(eye, n));\n"
    "    vBase = aColor.rgb * 4.0;\n"
    "    vRim = aColor2.rgb * 8.0;\n"
    "    gl_Position = wvp * vec4(world, 1.0);\n"
    "    FINISH;\n"
    "}\n";

/* bs13_piece_m with a rim alpha of zero. */
static const char BEAM_BOX_F[] =
    "in highp vec3 vEye;\n"
    "in vec3 vBase;\n"
    "in vec3 vRim;\n"
    "void main() {\n"
    "    highp float edge = 1.0 - max(0.0, vEye.z * inversesqrt(max(dot(vEye, vEye), 0.000001)));\n"
    "    edge *= edge; edge *= edge;\n"
    "    if (edge > 0.6667) discard;\n"
    "    fragColor = vec4(sqrt(mix(vBase, vRim, edge)), 1.0);\n"
    "}\n";

static const char BEAM_TRAIL_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    BEAM_INSTANCE_V
    "out vec2 vTexcoord;\n"
    "out vec4 vColor;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(beam_world(aPosition), 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vColor = aColor;\n"
    "    FINISH;\n"
    "}\n";

/* aEye: the UV scale and offset. It shares the Xels' name because all 16 GL attribute slots are taken. */
static const char FX_MESH_INSTANCE_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aEye;\n"
    BEAM_INSTANCE_V
    "out vec2 vTexcoord;\n"
    "out vec4 vColor;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(beam_world(aPosition), 1.0);\n"
    "    vTexcoord = aTexcoord * aEye.xy + aEye.zw;\n"
    "    vColor = aColor;\n"
    "    FINISH;\n"
    "}\n";

/* aPosition: box centre and half edge; aCorner: corner and shade ramp; aTurn: scale times cos, sin. */
static const char BEAM_SQUARE_V[] =
    "in vec4 aPosition;\n"
    "in vec4 aCorner;\n"
    "in vec2 aTurn;\n"
    "in vec4 aColor2;\n"
    BEAM_INSTANCE_V
    "uniform vec4 uBeamRight;\n"
    "uniform vec4 uBeamUp;\n"
    "out vec2 vTexcoord;\n"
    "out vec4 vColor;\n"
    "void main() {\n"
    "    vec2 c = (aCorner.xy * 2.0 - 1.0) * aPosition.w * uBeamRight.w;\n"
    "    vec2 p = vec2(c.x * aTurn.x - c.y * aTurn.y, c.x * aTurn.y + c.y * aTurn.x);\n"
    "    vec3 world = beam_world(aPosition.xyz) + uBeamRight.xyz * p.x + uBeamUp.xyz * p.y;\n"
    "    gl_Position = wvp * vec4(world, 1.0);\n"
    "    vTexcoord = aCorner.xy;\n"
    "    vColor = mix(aColor, aColor2, aCorner.z);\n"
    "    FINISH;\n"
    "}\n";
static const char BEAM_SQUARE_F[] =
    "in vec4 vColor;\n"
    "void main() { fragColor = vec4(vColor.rgb, 1.0); }\n";

/* bs13_piece_m: reproduce pack_tangent_eye's U8N varyings before interpolation. */
static const char FX_TRINITY_XEL_INSTANCE_V[] =
    "in vec3 aPosition;\n"
    "in vec4 aTangent;\n"
    "in vec4 aNormal;\n"
    "in vec4 aRow0;\n"
    "in vec4 aRow1;\n"
    "in vec4 aRow2;\n"
    "in vec4 aEye;\n"
    "in vec2 aRim;\n"
    "in vec4 aColor;\n"
    "in vec4 aColor2;\n"
    "uniform mat4 wvp;\n"
    "out vec2 vTexcoord;\n"
    "out vec4 vColor;\n"
    "out vec4 vColor2;\n"
    "void main() {\n"
    "    vec4 p = vec4(aPosition, 1.0);\n"
    "    vec3 world = vec3(dot(aRow0, p), dot(aRow1, p), dot(aRow2, p));\n"
    "    vec3 eye = (aEye.xyz - aPosition) * aEye.w;\n"
    "    vec3 n = aNormal.xyz * 2.0 - 1.0;\n"
    "    vec3 t = aTangent.xyz * 2.0 - 1.0;\n"
    "    float side = aNormal.w * 2.0 - 1.0;\n"
    "    vec3 b = side * cross(n, t);\n"
    "    t = side * cross(b, n);\n"
    "    vec3 encoded = clamp(0.5 + 0.5 * vec3(dot(eye, t), dot(eye, b), dot(eye, n)), 0.0, 1.0);\n"
    "    vColor2 = vec4(floor(encoded * 255.0 + 0.5) / 255.0, aColor2.a);\n"
    "    vTexcoord = aRim;\n"
    "    vColor = aColor;\n"
    "    gl_Position = wvp * vec4(world, 1.0);\n"
    "    FINISH;\n"
    "}\n";

/* bs13_piece_m: interpolate ParticleColor and DynamicParameter using the fourth-power view term. */
static const char FX_TRINITY_XEL_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor, vColor2;\n"
    "void main() {\n"
    "    highp vec3 eye = vColor2.rgb * 2.0 - 1.0;\n"
    "    highp float edge = 1.0 - max(0.0, eye.z * inversesqrt(max(dot(eye, eye), 0.000001)));\n"
    "    edge *= edge; edge *= edge;\n"
    "    if (mix(vColor.a, 1.0, edge) < 0.3333) discard;\n"
    "    vec3 rgb = mix(vColor.rgb * 4.0, vec3(vTexcoord, vColor2.a), edge);\n"
    "    fragColor = vec4(sqrt(max(rgb, vec3(0.0))), 1.0);\n"
    "}\n";

/* bs02_ice_m (45aa777c…) and additive bs02_ice02_m (3781985c…) share the packed tangent-space eye. */
static const char FX_RAY_ICE_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "in vec4 vColor2;\n"
    "uniform sampler2D t0;\n"
    "void main() {\n"
    "    vec4 ice = texture(t0, vTexcoord);\n"
    "    vec3 base = pow(clamp(ice.rgb / max(ice.a, 0.0001), 0.0, 1.0), vec3(2.2));\n"
    "    highp vec3 eye = vColor2.rgb * 2.0 - 1.0;\n"
    "    float facing = clamp(eye.z * inversesqrt(max(dot(eye, eye), 0.00001)), 0.0, 1.0);\n"
    // Grounding's SelectionColor is zero; both maps author mesh DynamicParameter RGB as (0.2, 0.6, 2).
    "    if (vColor2.a > 0.5) {\n"
    "        float edge = 1.0 - facing;\n"
    "        edge *= edge; edge *= edge;\n"
    "        vec3 particle = vColor.rgb * 4.0 / max(vColor.a, 0.0001);\n"
    "        vec3 tint = mix(particle, vec3(0.2, 0.6, 2.0), edge);\n"
    "        fragColor = vec4(ice.rgb * pow(tint, vec3(1.0 / 2.2)) * (1.4 * vColor.a), 0.0);\n"
    "        return;\n"
    "    }\n"
    "    vec3 rgb = mix(base, vec3(0.3, 0.8, 1.0), pow(1.0 - facing, 0.9));\n"
    "    fragColor = vec4(pow(rgb, vec3(1.0 / 2.2)) * ice.a * (vColor.rgb * 4.0), ice.a * vColor.a);\n"
    "}\n";

/* Bs10_Gimmick / Base (83e07265…): masked, 1/8 shadowed diffuse, geometric blue rim, no Sp_color.
   Approximate the retail shadow and rim lookups with ramps to keep this a two-texture pass. */
static const char FX_BS16_PUCK_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor2;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "void main() {\n"
    "    vec4 base = texture(t0, vTexcoord);\n"
    "    if (base.a < 0.3333) discard;\n"
    "    vec3 n = clamp(texture(t1, vTexcoord).rgb * 2.0 - 1.0, 0.0, 1.0);\n"
    "    float nz = n.z * inversesqrt(max(dot(n, n), 0.00001));\n"
    "    float shadow = mix(0.55, 1.0, nz);\n"
    "    vec3 eye = vColor2.rgb * 2.0 - 1.0;\n"
    "    float edge = 1.0 - clamp(eye.z * inversesqrt(max(dot(eye, eye), 0.00001)), 0.0, 1.0);\n"
    "    edge *= edge;\n"
    "    vec3 rgb = pow(clamp(base.rgb / base.a, 0.0, 1.0), vec3(2.2)) * (0.125 * shadow);\n"
    "    rgb += vec3(0.502, 0.753, 1.0) * (0.035 * edge * edge);\n"
    "    fragColor = vec4(pow(rgb, vec3(1.0 / 2.2)), 1.0);\n"
    "}\n";

/* eff_stUp_m: repeat the same linear red mask with two different material Time offsets. */
static const char FX_RAY_CLOAK_FLASH_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "uniform sampler2D t0;\n"
    "uniform highp vec4 uCloakScroll;\n"
    "void main() {\n"
    "    float mask = texture(t0, vTexcoord + uCloakScroll.xy).r * texture(t0, vTexcoord + uCloakScroll.zw).r;\n"
    "    fragColor = vec4(vColor.rgb * 4.0, vColor.a) * mask;\n"
    "}\n";

/* eff_antigravity_m: keep the envelope fixed while the two water layers rise at different speeds. */
static const char FX_UPDRAFT_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform highp vec4 uUpdraft;\n"
    "void main() {\n"
    "    vec2 uv = vTexcoord;\n"
    "    vec2 p = vec2(uv.x - 1.0, -1.0);\n"
    "    const float c = -0.029200, s = 0.999574;\n"
    "    vec2 a = mat2(c, -s, s, c) * p + (s + 1.0);\n"
    "    vec2 b = mat2(c, s, -s, c) * p + (s + 1.0);\n"
    "    float edge = min(0.7, texture(t0, a).r * texture(t0, b).r * uUpdraft.z);\n"
    "    vec2 st = uv * vec2(1.0, 3.0);\n"
    "    float detail = texture(t1, st + vec2(0, fract(uUpdraft.w * 0.45))).r\n"
    "                 * texture(t1, st * uUpdraft.xy + vec2(0, fract(uUpdraft.w * 0.25))).r;\n"
    "    float emission = min(1.0, 10.0 * edge * texture(t0, uv + vec2(0, 0.01)).r * detail);\n"
    "    fragColor = vec4(vColor.rgb * (4.0 * emission), 0.0);\n"
    "}\n";

static const char FX_EXPLOSION_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor;\n"
    "in vec4 vColor2;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform vec4 uCoverage;\n"
    "void main() {\n"
    "    vec3 x = texture(t1, vTexcoord * 2.0).rgb;\n"
    "    float e = texture(t0, vTexcoord).r;\n"
    "    if (e * e <= vColor2.r || x.r * x.r * vColor.a <= 0.3333) discard;\n"
    "    fragColor = vec4(saturate(x * vColor.rgb * 2.0) * uCoverage.x, uCoverage.x);\n"
    "}\n";

static const char FX_SMOKE_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aColor;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uScroll;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vA;\n"
    "out vec2 vB;\n"
    "out vec4 vColor;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vA = vec2(aTexcoord.x + 1.0, aTexcoord.y * 1.2 + 0.3 * uScroll.x);\n"
    "    vB = aTexcoord + uScroll.x * vec2(0.1, 0.4);\n"
    "    vColor = vec4(2.0 * sqrt(aColor.rgb), aColor.a);\n"
    "    FINISH;\n"
    "}\n";

/* Textures from effects_pack_smoke (x^1.1, smoke.g = the noise at vA); vColor.rgb = 2 sqrt(colour). */
static const char FX_SMOKE_F[] =
    "in highp vec2 vTexcoord;\n"
    "in highp vec2 vA;\n"
    "in highp vec2 vB;\n"
    "in vec4 vColor;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "void main() {\n"
    "    vec2 a = texture(t0, vA).rg;\n"
    "    float b = texture(t1, vB).r;\n"
    "    float e = texture(t2, vTexcoord).r;\n"
    "    float alpha = min((a.y * a.y * 6.0 + b * b) * a.x * a.x * vColor.a * e * e, 1.0);\n"
    "    fragColor = vec4(a.x * vColor.rgb * alpha, alpha);\n"
    "}\n";

/* Sky stays at reverse-Z far depth, even where a stage extends beyond its authored dome. */
static const char SKY_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uScroll;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vA;\n"
    "out vec2 vB;\n"
    "out vec2 vC;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    gl_Position.z = 0.0;\n"
    "    vTexcoord = aTexcoord;\n"
    "    vec2 w = aTexcoord * vec2(2.0, 1.0);\n"
    "    vA = w + vec2(uScroll.x, 0.0);\n"
    "    vB = w + vec2(uScroll.y, 0.0);\n"
    "    vC = aTexcoord * vec2(-3.0, 1.0) + vec2(uScroll.z, 0.0);\n"
    "    FINISH;\n"
    "}\n";

static const char SKY_F[] =
    "in highp vec2 vTexcoord;\n"
    "in highp vec2 vA;\n"
    "in highp vec2 vB;\n"
    "in highp vec2 vC;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "void main() {\n"
    "    vec4 a = texture(t1, vA), b = texture(t1, vB), c = texture(t1, vC);\n"
    "    vec2 m = (b.bg * 0.5 + a.rg) * 0.5;\n"
    "    float cloud = saturate(m.x * (1.0 + c.r)), haze = m.y * (1.0 + c.b);\n"
    "    vec3 g = texture(t0, vTexcoord).rgb;\n"
    "    vec3 o = mix(mix(g * g, vec3(1.0), cloud), vec3(0.2873), haze);\n"
    "    fragColor = vec4(sqrt(o), 0.0);\n"
    "}\n";

static const char SKY01_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uScroll;\n"
    "uniform vec4 uEye;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vA;\n"
    "out vec2 vB;\n"
    "out vec2 vC;\n"
    "out vec3 vDir;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    gl_Position.z = 0.0;\n"
    "    vTexcoord = aTexcoord;\n"
    "    vec2 w = aTexcoord * vec2(2.0, 1.0);\n"
    "    vA = w + vec2(uScroll.x, 0.0);\n"
    "    vB = w + vec2(uScroll.y, 0.0);\n"
    "    vC = aTexcoord * vec2(-3.0, 1.0) + vec2(uScroll.z, 0.0);\n"
    "    vDir = aPosition - uEye.xyz;\n"
    "    FINISH;\n"
    "}\n";

static const char SKY01_F[] =
    "in highp vec2 vTexcoord;\n"
    "in highp vec2 vA;\n"
    "in highp vec2 vB;\n"
    "in highp vec2 vC;\n"
    "in highp vec3 vDir;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform highp vec4 uSun;\n"
    "uniform vec4 uCore;\n"
    "uniform vec4 uGlow;\n"
    "void main() {\n"
    "    highp float c1 = texture(t1, vA).r, c2 = texture(t1, vB).r, c3 = texture(t1, vC).r;\n"
    "    highp float r = saturate((c2 * 0.5 + c1) * 0.5 * (1.0 + c3));\n"
    "    vec3 sky = texture(t0, vec2((0.5 + r * 63.0) / 64.0, vTexcoord.y)).rgb;\n"
    "    highp float t = length(normalize(vDir) - uSun.xyz) * uSun.w;\n"
    "    highp float core = 1.0 - smoothstep(0.35, 0.45, t), halo = saturate(1.0 - (t - 0.25) / 0.75);\n"
    "    halo = halo * halo * 0.95;\n"
    "    highp float a = core + (1.0 - core) * halo;\n"
    "    vec3 disc = mix(uGlow.rgb, uCore.rgb, core / max(a, 0.0001));\n"
    "    fragColor = vec4(mix(sky, disc, a), a);\n"
    "}\n";

/* src/material_fx.h, pair with lit_v. */
static const char LED_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform highp vec4 uScroll;\n"
    "highp vec3 lin(vec4 c) { return pow(max(c.rgb, 0.0001), vec3(2.2)); }\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord;\n"
    "    highp vec3 a = lin(texture(t0, uv + vec2(uScroll.x, 0.0))) * lin(texture(t0, vec2(uv.x + uScroll.y, -uv.y))) *\n"
    "                   lin(texture(t1, uv + vec2(0.0, uScroll.z))) * lin(texture(t1, uv + vec2(0.0, uScroll.w)));\n"
    "    highp vec3 e = pow(max(vec3(0.0, 1.5, 3.0) * (1.0 - texture(t2, uv).a) * a, 0.0001), vec3(1.0 / 2.2));\n"
    "    fragColor = vec4(e, max(e.r, max(e.g, e.b)));\n"
    "}\n";

static const char LAB_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform highp vec4 uLab;\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord, maskUV = vLightcoord;\n"
    "    highp vec2 wallUV = uLab.y > 1.5 ? maskUV : uv;\n"
    "    highp vec3 band = pow(max(texture(t1, wallUV + vec2(0.0, uLab.x)).rgb, 0.0001), vec3(2.2));\n"
    "    highp vec3 color;\n"
    "    highp float alpha = 1.0;\n"
    "    if (uLab.y > 0.5 && uLab.y < 1.5) {\n"
    "        vec4 edge = texture(t2, maskUV);\n"
    "        color = pow(max(texture(t0, uv).rgb, 0.0001), vec3(2.2)) * saturate(band + 0.6) +\n"
    "                pow(max(edge.rgb, 0.0001), vec3(2.2));\n"
    "        alpha = saturate(edge.a * 10.0);\n"
    "    } else {\n"
    "        color = band * vec3(0.0, 1.0, 0.6) + pow(max(texture(t2, wallUV * 4.0).rgb, 0.0001), vec3(2.2)) +\n"
    "                vec3(0.0, 0.1, 0.6);\n"
    "        if (uLab.y > 1.5) {\n"
    "            vec4 panel = texture(t0, uv);\n"
    "            color = mix(color, pow(max(panel.rgb, 0.0001), vec3(2.2)), saturate(panel.a * uLab.z));\n"
    "        }\n"
    "    }\n"
    "    fragColor = vec4(pow(max(color, 0.0001), vec3(1.0 / 2.2)), alpha);\n"
    "}\n";

static const char HOLO_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform highp vec4 uHolo;\n"
    "void main() {\n"
    "    highp vec2 d = vTexcoord - 0.5;\n"
    "    highp vec2 r = vec2(uHolo.x * d.x - uHolo.y * d.y, uHolo.y * d.x + uHolo.x * d.y) + 0.5;\n"
    "    highp vec4 a = texture(t0, vTexcoord);\n"
    "    highp vec3 b = texture(t1, r).rgb;\n"
    "    b *= b;\n"
    "    highp vec3 e = a.rgb * a.rgb * 2.0 + b * vec3(0.2, 2.0, 4.0);\n"
    "    fragColor = vec4(sqrt(e), saturate((b.r * 0.2 + a.a) * uHolo.z));\n"
    "}\n";

/* Street light pass (src/street_lights.h): positions relative to uOrigin (the light). */
static const char SPOT_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec2 aLightcoord;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uOrigin;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vLightcoord;\n"
    "out vec3 vWorld;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "    vWorld = aPosition - uOrigin.xyz;\n"
    "    FINISH;\n"
    "}\n";

#define SPOT_VARYINGS VARYINGS_LIT "in highp vec3 vWorld;\nuniform sampler2D t0;\nuniform sampler2D t1;\n"

static const char SPOT_F[] =
    SPOT_VARYINGS
    "uniform highp vec4 uLight;\n"
    "uniform highp vec4 uDir;\n"
    "uniform highp vec4 uColor;\n"
    "uniform highp vec4 uCone;\n"
    "uniform highp vec4 uTint;\n"
    "uniform highp vec4 uEye;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    if (uCone.z > 0.5 && c.a < 0.5) discard;\n"
    "    highp vec3 L = uLight.xyz - vWorld;\n"
    "    highp vec3 n = cross(dFdx(vWorld), dFdy(vWorld));\n"
    "    highp float f = dot(n, uEye.xyz - vWorld) < 0.0 ? -1.0 : 1.0;\n"
    "    highp float d2 = dot(L, L);\n"
    "    highp float r = inversesqrt(max(d2, 1e-12));\n"
    "    highp float x = max(saturate(1.0 - d2 * uLight.w), 0.0001);\n"
    "    highp float a = uCone.y == 2.0 ? x * x : pow(x, uCone.y);\n"
    "    highp float s = saturate((dot(L, -uDir.xyz) * r - uDir.w) * uCone.x);\n"
    "    highp float nl = saturate(dot(n, L) * f * r * inversesqrt(max(dot(n, n), 1e-12)));\n"
    "    vec3 m = texture(t1, vLightcoord).rgb * uTint.rgb;\n"
    "    vec3 add = uColor.rgb * (a * s * s * nl);\n"
    "    fragColor = vec4(c.rgb * (sqrt(m * m + add) - m), 0.0);\n"
    "}\n";

/* Pair pass: N.L per vertex from face normals, attenuation per pixel (see shaders_vita.c). */
static const char SPOT2_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec2 aLightcoord;\n"
    "in vec3 aNormal;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uOrigin;\n"
    "uniform vec4 uLight;\n"
    "uniform vec4 uLight2;\n"
    "uniform vec4 uEye;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vLightcoord;\n"
    "out vec3 vWorld;\n"
    "out vec2 vNl;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "    vec3 p = aPosition - uOrigin.xyz;\n"
    "    vWorld = p;\n"
    "    float f = dot(aNormal, uEye.xyz - p) < 0.0 ? -1.0 : 1.0;\n"
    "    vec3 L = uLight.xyz - p, L2 = uLight2.xyz - p;\n"
    "    vec2 d2 = vec2(dot(L, L), dot(L2, L2));\n"
    "    vNl = clamp(vec2(dot(aNormal, L), dot(aNormal, L2)) * f * inversesqrt(max(d2, 1e-12)), 0.0, 1.0);\n"
    "    FINISH;\n"
    "}\n";

static const char SPOT2_F[] =
    SPOT_VARYINGS
    "in vec2 vNl;\n"
    "uniform highp vec4 uLight;\n"
    "uniform highp vec4 uLight2;\n"
    "uniform highp vec4 uColor;\n"
    "uniform highp vec4 uColor2;\n"
    "uniform highp vec4 uFalloff;\n"
    "uniform highp vec4 uTint;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    if (uFalloff.y > 0.5 && c.a < 0.5) discard;\n"
    "    highp vec3 L = uLight.xyz - vWorld, L2 = uLight2.xyz - vWorld;\n"
    "    highp vec2 d2 = vec2(dot(L, L), dot(L2, L2));\n"
    "    highp vec2 x = max(saturate(1.0 - d2 * vec2(uLight.w, uLight2.w)), 0.0001);\n"
    "    highp vec2 a = uFalloff.x == 2.0 && uFalloff.z == 2.0 ? x * x : pow(x, uFalloff.xz);\n"
    "    vec3 m = texture(t1, vLightcoord).rgb * uTint.rgb;\n"
    "    vec3 add = uColor.rgb * (a.x * vNl.x);\n"
    "    vec3 add2 = uColor2.rgb * (a.y * vNl.y);\n"
    "    fragColor = vec4(c.rgb * (sqrt(m * m + add) + sqrt(m * m + add2) - 2.0 * m), 0.0);\n"
    "}\n";

/* RayEff1 / RayMant2 skinned base passes, with neutral diffuse lighting and no scene distortion. */
static const char RAY_HELMET_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform highp vec3 uXelParams;\n"
    "uniform highp vec4 uXelTint;\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord, detailUV = uXelParams.y * uv;\n"
    "    bool cape = uXelParams.y == 1.0;\n"
    "    highp float t = uXelParams.x;\n"
    "    highp vec2 a = fract(t * vec2(0.0, 0.25));\n"
    "    highp vec2 b = fract(t * vec2(-0.02, 0.25));\n"
    "    highp vec2 c = fract(t * vec2(0.02, 0.35));\n"
    "    highp vec2 d = fract(t * vec2(0.02, 0.25));\n"
    "    highp vec2 e = fract(t * vec2(-0.02, 0.20));\n"
    "    highp vec4 muff = texture(t1, uv);\n"
    "    highp vec4 flow = texture(t0, uv + a);\n"
    "    highp float noise = texture(t0, detailUV + b).b + texture(t0, detailUV + c).r;\n"
    "    highp float field = (muff.b * (flow.g + muff.r)) * noise + muff.a;\n"
    "    highp float mask = muff.g + field;\n"
    "    if (max(mask, muff.r) * uXelTint.a < 0.2) discard;\n"
    "    if (uXelParams.z > 0.5) { fragColor = vec4(0.0); return; }\n"
    "    highp float blue = cape ? flow.b : texture(t0, detailUV + a).b;\n"
    "    highp float detail = ((texture(t0, detailUV + d).g + texture(t0, detailUV + e).g) * field) * blue;\n"
    "    highp float gradeU = (abs(detail) >= 0.000001 ? detail * detail * muff.g : 0.0) + (mask + 0.3);\n"
    "    highp vec3 grade = texture(t2, vec2(gradeU, cape ? 0.5 : 0.0)).rgb;\n"
    "    highp vec3 emission = grade * (cape ? 1.0 : 0.3);\n"
    "    highp vec3 lin = emission + grade * muff.b;\n"
    "    fragColor = vec4(sqrt(lin) * uXelTint.rgb, " EMISSION_SHARE("emission", "lin") ");\n"
    "}\n";

/* BS13 base-pass mask/grade inputs. vLightcoord.y encodes the skinned normal's view cosine. */
static const char TRINITY_F[] =
    "in highp vec2 vTexcoord, vLightcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform sampler2D t3;\n"
    "uniform sampler2D t4;\n"
    "uniform sampler2D t5;\n"
    "uniform sampler2D t6;\n"
    "uniform highp vec4 uTrinity;\n"
    "uniform highp vec4 uTrinityTint;\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord;\n"
    "    highp float t = uTrinity.x;\n"
    "    if (uTrinity.y == 4.0) {\n"
    "        highp vec3 m = texture(t0, uv).rgb;\n"
    "        highp float n = texture(t1, uv + fract(t * vec2(-0.01, -0.10))).r +\n"
    "                        texture(t2, uv + fract(t * vec2(0.015, -0.15))).r;\n"
    "        highp float edge = 1.0 - clamp((vLightcoord.y - 0.015625) / 0.96875, 0.0, 1.0);\n"
    "        highp float f = pow(1.0 - edge * edge * edge, 10.0);\n"
    "        if (uTrinity.z * (m.b + f * (m.g + n)) < 0.05) discard;\n"
    "        if (uTrinity.w > 0.5) { fragColor = vec4(0.0); return; }\n"
    "        highp vec2 gradeUV = clamp(vec2(f * (m.r * n + m.g) * m.r, m.r), 0.0, 1.0);\n"
    "        highp vec3 detail4 = texture(t4, uv + fract(t * vec2(-0.50, -0.20))).rgb;\n"
    "        highp vec3 detail5 = texture(t5, uv + fract(t * vec2(0.015, -0.50))).rgb;\n"
    "        highp vec3 rgb = texture(t3, gradeUV).rgb + m.r * vec3(1.0, 0.05, 0.1) * detail4 * detail5;\n"
    "        fragColor = vec4(sqrt(rgb) * uTrinityTint.rgb * uTrinityTint.w, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    if (uTrinity.y >= 5.0) {\n"
    "        highp vec4 m = texture(t0, uv);\n"
    "        highp float nv = clamp((vLightcoord.y - 0.015625) / 0.96875, 0.0, 1.0);\n"
    "        highp float edge = 1.0 - nv; edge = edge * edge * edge; edge *= edge;\n"
    "        highp float n = texture(t3, uv + fract(t * vec2(-0.02, 0.20))).r +\n"
    "                        texture(t1, uv + fract(t * vec2(0.02, 0.25))).a;\n"
    "        highp float sub = texture(t1, uv + fract(t * vec2(0.0, 0.15))).b;\n"
    "        highp float a = m.g + m.a + m.b * (m.r + sub) * n - edge;\n"
    "        highp float pan = texture(t1, uv + fract(t * vec2(0.02, 0.15))).r +\n"
    "                          texture(t1, uv + fract(t * vec2(-0.02, 0.10))).g;\n"
    "        highp vec2 sm = texture(t5, uv).rg;\n"
    "        highp vec3 ramp = texture(t6, vec2(sm.r + sm.g * pan, 0.0)).rgb;\n"
    "        if (max(1.5 * m.r, a - edge) * ramp.r * uTrinity.z < 0.2) discard;\n"
    "        if (uTrinity.w > 0.5) { fragColor = vec4(0.0); return; }\n"
    "        highp vec3 grade = texture(t4, vec2(a, nv)).rgb;\n"
    "        if (uTrinity.y == 6.0) grade += pan * texture(t2, uv + fract(t * vec2(0.0, 0.25))).rgb;\n"
    "        fragColor = vec4(sqrt(mix(ramp, grade, ramp.b)) * uTrinityTint.rgb * uTrinityTint.w, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    highp vec2 p = uv + fract(t * vec2(-0.02, 0.18)), q = uv + fract(t * vec2(0.03, -0.22));\n"
    "    highp vec2 s = uv + fract(t * vec2(0.0, 0.26));\n"
    "    highp vec4 m = texture(t0, uv);\n"
    "    highp float n = texture(t1, p).r + texture(t2, q).r, sub = texture(t3, s).r;\n"
    "    highp float field = m.a + m.b * (m.r + sub) * n;\n"
    "    highp float a = m.g + field, coverage = max(m.r, a);\n"
    "    highp vec3 color;\n"
    "    if (uTrinity.y == 2.0) {\n"
    "        highp float edge = 1.0 - clamp((vLightcoord.y - 0.015625) / 0.96875, 0.0, 1.0);\n"
    "        edge = edge * edge * edge; edge *= edge;\n"
    "        coverage = max(1.5 * m.r, a - 2.0 * edge);\n"
    "        color = texture(t4, vec2(a - edge, -edge)).rgb;\n"
    "    } else {\n"
    "        highp float d = sub * field * (texture(t3, uv + fract(t * vec2(0.02, 0.35))).r +\n"
    "                                     texture(t3, uv + fract(t * vec2(-0.03, 0.20))).r);\n"
    "        highp float gu = a + (uTrinity.y == 3.0 ? 0.0 : m.g * d * d);\n"
    "        color = texture(t4, vec2(gu, 0.5)).rgb * (1.5 + m.b);\n"
    "        highp vec4 sm = texture(t5, uv);\n"
    "        highp vec3 ramp = texture(t6, vec2(sm.r + sm.g * n, 0.0)).rgb;\n"
    "        color = mix(ramp, color, ramp.b);\n"
    "    }\n"
    "    if (coverage * uTrinity.z < 0.2) discard;\n"
    "    color *= vec3(1.0, uTrinityTint.w, uTrinityTint.w);\n"
    "    fragColor = uTrinity.w > 0.5 ? vec4(0.0) : vec4(sqrt(color) * uTrinityTint.rgb, 1.0);\n"
    "}\n";

/* Bs13C_bud / Bs13B_bud: the petals dissolve along U while they open. t0 = diffuse, t1 = opening mask, t2..t4 = glow
   layers, t5 = toon LUT; uTrinity = time, mask offset, mask scale, depth only. Keep in step with shaders_vita.c. */
static const char PETAL_F[] =
    "in highp vec2 vTexcoord, vLightcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform sampler2D t3;\n"
    "uniform sampler2D t4;\n"
    "uniform sampler2D t5;\n"
    "uniform highp vec4 uTrinity;\n"
    "uniform vec4 uTrinityTint;\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord;\n"
    "    vec4 c = texture(t0, uv);\n"
    "    if (texture(t1, vec2(uv.x * uTrinity.z + uTrinity.y, uv.y)).r * c.a < 0.1) discard;\n"
    "    if (uTrinity.w > 0.5) { fragColor = vec4(0.0); return; }\n"
    "    vec3 glow = texture(t2, uv + vec2(0.0, fract(0.21 * uTrinity.x))).rgb *\n"
    "                texture(t3, uv - vec2(fract(0.3 * uTrinity.x), 0.0)).rgb * texture(t4, uv).rgb;\n"
    "    vec3 d = c.rgb * c.rgb + glow;\n"
    "    vec4 l = texture(t5, vLightcoord);\n"
    "    vec3 lin = d * l.rgb * 2.0 + l.a * sqrt(sqrt(d));\n"
    "    fragColor = vec4(sqrt(lin) * uTrinityTint.rgb, 0.0);\n"
    "}\n";

/* Character toon shading (tools/export_character.py shade_lut). Pairs with lit_v. */
static const char CHAR_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform vec4 uRim;\n"
    "uniform vec4 uTint;\n"
    "uniform vec4 uPhoton;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    if (c.a < uRim.a) discard;\n"
    "    vec4 l = texture(t1, vLightcoord);\n"
    "    float mask = uPhoton.a > 0.5 ? 1.0 - texture(t2, vTexcoord).a : 2.0 - 2.0 * c.a;\n"
    "    vec3 p = mask * uPhoton.rgb;\n"
    "    vec3 lin = c.rgb * c.rgb * l.rgb * 2.0 + l.a * uRim.rgb * sqrt(c.rgb) + p;\n"
    "    fragColor = vec4(sqrt(lin) * uTint.rgb, uTint.a < 1.0 ? uTint.a : " EMISSION_SHARE("p", "lin") ");\n"
    "}\n";

/* W08 Change_Hide = 0.5: normal lighting is floor-gated off. The alpha blend supplies the undistorted scene
   term; the shader supplies the low base term and RayBase's rim. A negative cutoff uses soft texture coverage. */
static const char RAY_CLOAK_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform vec4 uCloakRim;\n"
    "uniform vec4 uCloakTint;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    if (c.a < uCloakRim.a) discard;\n"
    "    float rim = texture(t1, vLightcoord).a;\n"
    "    vec3 foreground = 0.125 * c.rgb * c.rgb + rim * uCloakRim.rgb * sqrt(c.rgb);\n"
    "    float coverage = uCloakRim.a < 0.0 ? c.a : 1.0;\n"
    "    fragColor = vec4(sqrt(foreground) * uCloakTint.rgb, coverage * uCloakTint.a);\n"
    "}\n";

static const char CHAR_GLASS_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform vec4 uRim;\n"
    "uniform vec4 uTint;\n"
    "uniform vec4 uPhoton;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    vec4 l = texture(t1, vLightcoord);\n"
    "    bool masked = uPhoton.a > 0.5;\n"
    "    float mask = masked ? 1.0 - texture(t2, vTexcoord).a : 1.0;\n"
    "    vec3 lin = c.rgb * c.rgb * l.rgb * 2.0 + l.a * uRim.rgb * sqrt(c.rgb) + mask * uPhoton.rgb;\n"
    "    float alpha = masked ? c.a * uTint.a : c.a + l.a * (1.0 - c.a);\n"
    "    fragColor = vec4(sqrt(lin) * uTint.rgb, alpha);\n"
    "}\n";

/* Up to four projectile point lights in one additive pass (src/dyn_lights.h). */
#define DYN4_SOURCE(ALPHA_TEST)                                                                                     \
    SPOT_VARYINGS                                                                                                 \
    "uniform highp vec4 uLight0;\n"                                                                                \
    "uniform highp vec4 uLight1;\n"                                                                                \
    "uniform highp vec4 uLight2;\n"                                                                                \
    "uniform highp vec4 uLight3;\n"                                                                                \
    "uniform highp vec4 uColor0;\n"                                                                                \
    "uniform highp vec4 uColor1;\n"                                                                                \
    "uniform highp vec4 uColor2;\n"                                                                                \
    "uniform highp vec4 uColor3;\n"                                                                                \
    "uniform highp vec4 uTint;\n"                                                                                  \
    "uniform highp vec4 uEye;\n"                                                                                   \
    "void main() {\n"                                                                                              \
    "    vec4 c = texture(t0, vTexcoord);\n" ALPHA_TEST                                                             \
    "    highp vec3 n = cross(dFdx(vWorld), dFdy(vWorld));\n"                                                        \
    "    highp float f = dot(n, uEye.xyz - vWorld) < 0.0 ? -1.0 : 1.0;\n"                                            \
    "    highp vec3 L0 = uLight0.xyz - vWorld, L1 = uLight1.xyz - vWorld, L2 = uLight2.xyz - vWorld,\n"               \
    "               L3 = uLight3.xyz - vWorld;\n"                                                                    \
    "    highp vec4 d2 = vec4(dot(L0, L0), dot(L1, L1), dot(L2, L2), dot(L3, L3));\n"                                 \
    "    highp vec4 a = saturate(1.0 - d2 * vec4(uLight0.w, uLight1.w, uLight2.w, uLight3.w));\n"                     \
    "    highp vec4 nl = saturate(vec4(dot(n, L0), dot(n, L1), dot(n, L2), dot(n, L3)) * f *\n"                        \
    "                             inversesqrt(max(d2 * dot(n, n), 1e-12)));\n"                                        \
    "    highp vec4 w = a * a * nl;\n"                                                                              \
    "    highp vec3 add = uColor0.rgb * w.x + uColor1.rgb * w.y + uColor2.rgb * w.z + uColor3.rgb * w.w;\n"            \
    "    vec3 m = texture(t1, vLightcoord).rgb * uTint.rgb;\n"                                                        \
    "    fragColor = vec4(c.rgb * (sqrt(m * m + add) - m), 0.0);\n"                                                  \
    "}\n"
static const char DYN4_F[] = DYN4_SOURCE("    if (uTint.w > 0.5 && c.a < 0.5) discard;\n");
static const char DYN4_OPAQUE_F[] = DYN4_SOURCE("");

#define DYN1_SOURCE(ALPHA_TEST)                                                                                     \
    SPOT_VARYINGS                                                                                                 \
    "uniform highp vec4 uLight0;\n"                                                                                \
    "uniform highp vec4 uColor0;\n"                                                                                \
    "uniform highp vec4 uTint;\n"                                                                                  \
    "uniform highp vec4 uEye;\n"                                                                                   \
    "void main() {\n"                                                                                              \
    "    vec4 c = texture(t0, vTexcoord);\n" ALPHA_TEST                                                             \
    "    highp vec3 n = cross(dFdx(vWorld), dFdy(vWorld));\n"                                                        \
    "    highp vec3 L = uLight0.xyz - vWorld;\n"                                                                    \
    "    highp float d2 = dot(L, L);\n"                                                                            \
    "    highp float a = saturate(1.0 - d2 * uLight0.w);\n"                                                          \
    "    highp float s = dot(n, L);\n"                                                                             \
    "    if (dot(n, uEye.xyz - vWorld) < 0.0) s = -s;\n"                                                            \
    "    highp float w = a * a * saturate(s * inversesqrt(max(d2 * dot(n, n), 1e-12)));\n"                            \
    "    vec3 m = texture(t1, vLightcoord).rgb * uTint.rgb;\n"                                                        \
    "    fragColor = vec4(c.rgb * (sqrt(m * m + uColor0.rgb * w) - m), 0.0);\n"                                       \
    "}\n"
static const char DYN1_F[] = DYN1_SOURCE("    if (uTint.w > 0.5 && c.a < 0.5) discard;\n");
static const char DYN1_OPAQUE_F[] = DYN1_SOURCE("");

/* The Prison's second group often contains two lights: do not evaluate two black padding slots. */
#define DYN2_SOURCE(ALPHA_TEST)                                                                                     \
    SPOT_VARYINGS                                                                                                 \
    "uniform highp vec4 uLight0;\nuniform highp vec4 uLight1;\n"                                                     \
    "uniform highp vec4 uColor0;\nuniform highp vec4 uColor1;\n"                                                     \
    "uniform highp vec4 uTint;\nuniform highp vec4 uEye;\n"                                                          \
    "void main() {\n"                                                                                              \
    "    vec4 c = texture(t0, vTexcoord);\n" ALPHA_TEST                                                             \
    "    highp vec3 n = cross(dFdx(vWorld), dFdy(vWorld));\n"                                                        \
    "    highp float f = dot(n, uEye.xyz - vWorld) < 0.0 ? -1.0 : 1.0;\n"                                           \
    "    highp vec3 L0 = uLight0.xyz - vWorld, L1 = uLight1.xyz - vWorld;\n"                                         \
    "    highp vec2 d2 = vec2(dot(L0, L0), dot(L1, L1));\n"                                                         \
    "    highp vec2 a = saturate(1.0 - d2 * vec2(uLight0.w, uLight1.w));\n"                                          \
    "    highp vec2 nl = saturate(vec2(dot(n, L0), dot(n, L1)) * f * inversesqrt(max(d2 * dot(n, n), vec2(1e-12))));\n" \
    "    highp vec2 w = a * a * nl;\n"                                                                              \
    "    highp vec3 add = uColor0.rgb * w.x + uColor1.rgb * w.y;\n"                                                  \
    "    vec3 m = texture(t1, vLightcoord).rgb * uTint.rgb;\n"                                                        \
    "    fragColor = vec4(c.rgb * (sqrt(m * m + add) - m), 0.0);\n"                                                 \
    "}\n"
static const char DYN2_OPAQUE_F[] = DYN2_SOURCE("");
static const char DYN2_MASKED_F[] = DYN2_SOURCE("    if (c.a < 0.5) discard;\n");

/* MN_Fogsheet (BATCH_FOG): uFog = x, fogcontrast, TextureScaleV, Falloff (pow(|N.V|) with the per-pixel view ray). */
static const char FOG_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec2 aLightcoord;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uEye;\n"
    "out vec2 vTexcoord;\n"
    "out vec3 vView;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vView = aPosition - uEye.xyz;\n"
    "    FINISH;\n"
    "}\n";

static const char FOG_F[] =
    "in highp vec2 vTexcoord;\n"
    "in highp vec3 vView;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform highp vec4 uFog;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    float n = (texture(t1, vTexcoord + vec2(0.2, -0.5) * uFog.x).r +\n"
    "               texture(t1, vTexcoord * uFog.z - 0.2 * uFog.x).r) * 0.5;\n"
    "    highp vec3 normal = cross(dFdx(vView), dFdy(vView));\n"
    "    highp float facing = abs(dot(normal, vView)) * inversesqrt(max(dot(normal, normal) * dot(vView, vView), 1e-20));\n"
    "    float fade = uFog.w > 0.0 ? pow(facing, uFog.w) : 1.0;\n"
    "    fragColor = vec4(c.rgb, sqrt(saturate(((n - 0.5) * uFog.y + 0.5) * c.a) * fade));\n"
    "}\n";

static const char ENERGY_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform highp vec4 uEnergy;\n"
    "void main() {\n"
    "    float g = clamp(uEnergy.w - 1.0, 0.0, 1.0), p = clamp(uEnergy.w, 0.0, 1.0) - g;\n"
    "    highp vec2 w = vTexcoord * vec2(0.5 + 0.5 * g, 1.0);\n"
    "    highp vec4 n = texture(t2, (w + uEnergy.y * vec2((1.0 - p) * (1.0 - g), p + g)) * (1.0 + g));\n"
    "    highp vec2 d = mix(n.gb, n.rg, g);\n"
    "    vec3 e = texture(t1, w + uEnergy.x * vec2(1.0 - g, g) + d).rgb;\n"
    "    e *= e;\n"
    "    float a = (1.0 - vTexcoord.y) * (0.0667 + 0.2 * p);\n"
    "    vec3 f = e + (1.0 - e) * a;\n"
    "    vec3 o = texture(t0, vTexcoord).rgb * uEnergy.z * sqrt(f);\n"
    "    fragColor = vec4(o, max(o.r, max(o.g, o.b)));\n"
    "}\n";

static const char PIPE_GLOW_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform highp vec4 uGlow;\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord, p = vec2(uGlow.y, 0.0);\n"
    "    vec3 f = texture(t1, uv + vec2(uGlow.x, 0.0)).rgb * texture(t1, uv * 1.5 + p).rgb *\n"
    "             texture(t2, uv * vec2(0.5, 1.0) + p).rgb * texture(t2, uv * vec2(1.0, 0.1) + p).rgb;\n"
    "    vec3 o = texture(t0, uv).rgb * uGlow.z * f;\n"
    "    fragColor = vec4(o, max(o.r, max(o.g, o.b)));\n"
    "}\n";

static const char CHALLENGE_BOX_F[] =
    VARYINGS_LIT
    "uniform sampler2D t1;\n"
    "uniform highp vec4 uBox;\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord;\n"
    "    highp vec2 turned = vec2(dot(vec2(0.086609, -0.996242), uv), dot(vec2(0.996242, 0.086609), uv));\n"
    "    vec4 m = texture(t1, uv);\n"
    "    vec4 l = pow(vec4(m.rb, texture(t1, turned + vec2(uBox.y, 0.0)).g, texture(t1, uv + vec2(uBox.x, 0.0)).g),\n"
    "                 vec4(2.2));\n"
    "    vec3 e = (1.25 * l.y * l.z + 1.3 * l.x * l.w) * (l.y * vec3(0.0, 0.5, 2.0) + l.x * vec3(0.0, 0.1, 0.3)) +\n"
    "             m.a * vec3(0.0, 0.5, 1.2);\n"
    "    e = pow(clamp(e, 0.0, 1.0), vec3(1.0 / 2.2));\n"
    "    fragColor = vec4(e, max(e.g, e.b));\n"
    "}\n";

static const char FOUNTAIN_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform highp vec4 uFountain;\n"
    "void main() {\n"
    "    highp float t = uFountain.x;\n"
    "    bool basin = uFountain.y > 0.5;\n"
    "    highp vec2 a = basin ? 2.0 * vTexcoord + t * vec2(0.1, -0.1) : vTexcoord + vec2(0.0, -t);\n"
    "    highp vec2 b = vTexcoord + t * (basin ? vec2(-0.1, -0.15) : vec2(0.0, -0.8));\n"
    "    vec4 c = texture(t0, a);\n"
    "    float mask = c.a * texture(t0, b).a;\n"
    "    fragColor = vec4(c.rgb, basin ? min(0.3 + 3.0 * mask, 1.0) : mask);\n"
    "}\n";

/* Gm12 big monitor (src/tutorial_monitor.h). */
static const char MONITOR_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec2 aLightcoord;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uUv;\n"
    "uniform vec4 uScroll;\n"
    "out vec2 vImg;\n"
    "out vec2 vUv;\n"
    "out vec2 vScan;\n"
    "out vec2 vText;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vUv = uScroll.w > 0.5 ? aLightcoord : aTexcoord;\n"
    "    vImg = vUv * uUv.xy + uUv.zw;\n"
    "    vScan = vUv + uScroll.xy;\n"
    "    vText = aLightcoord + vec2(uScroll.z, 0.0);\n"
    "    FINISH;\n"
    "}\n";

#define MONITOR_VARYINGS "in highp vec2 vImg;\nin highp vec2 vUv;\nin highp vec2 vScan;\nin highp vec2 vText;\n"

static const char MONITOR_NEWS_F[] =
    MONITOR_VARYINGS
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform sampler2D t3;\n"
    "uniform vec4 uFlash;\n"
    "uniform vec4 uSelect;\n"
    "void main() {\n"
    "    vec4 i = texture(t0, vImg);\n"
    "    vec3 f = texture(t1, vImg).rgb;\n"
    "    vec3 c = i.rgb * i.rgb + clamp(i.a * uFlash.x + dot(f * f, uSelect.rgb) * uFlash.y, 0.0, 0.2);\n"
    "    vec4 t = texture(t2, vUv);\n"
    "    c = mix(c, t.rgb * t.rgb, t.a);\n"
    "    float n = texture(t3, vText).r;\n"
    "    n *= n;\n"
    "    c = mix(c, vec3(n), n);\n"
    "    float g = texture(t3, vScan).g;\n"
    "    fragColor = vec4(sqrt(max(c * saturate(g * g + 0.6), 0.0)), 1.0);\n"
    "}\n";

static const char MONITOR_PLAIN_F[] =
    MONITOR_VARYINGS
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform vec4 uFlash;\n"
    "void main() {\n"
    "    vec3 x = texture(t0, vImg).rgb;\n"
    "    x = saturate(mix(x * x, vec3(1.0), uFlash.z));\n"
    "    if (uFlash.w > 0.5) {\n"
    "        vec3 n = texture(t1, vScan).rgb; n *= n;\n"
    "        if (uFlash.w > 7.5) x = vec3(dot(x, vec3(.3, .59, .11))) * n;\n"
    "        else if (uFlash.w > 3.5) {\n"
    "            if (uFlash.w < 4.5) x = vec3(dot(x, vec3(.3, .59, .11)));\n"
    "            if (uFlash.w < 5.5) x *= vec3(.28, .76, 1.0);\n"
    "            if (uFlash.w > 6.5) x = saturate(mix(x, vec3(1.0), n * uFlash.x));\n"
    "            else x *= saturate(n + .6);\n"
    "        }\n"
    "        if (uFlash.w < 1.5) x *= saturate(n + 0.6);\n"
    "        else if (uFlash.w < 2.5) x = saturate(mix(x, vec3(1.0), n * uFlash.x));\n"
    "        fragColor = vec4(sqrt(x), 1.0); return;\n"
    "    }\n"
    "    float g = texture(t1, vScan).g;\n"
    "    fragColor = vec4(sqrt(x * saturate(g * g + 0.6)), 1.0);\n"
    "}\n";

const SceGxmProgram texture_v_gxp_start = {"texture_v", TEXTURE_V, 0};
const SceGxmProgram texture_f_gxp_start = {"texture_f", TEXTURE_F, 1};
const SceGxmProgram texture_tint_f_gxp_start = {"texture_tint_f", TEXTURE_TINT_F, 1};

static const char GRADE_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "void main() {\n"
    "    highp vec3 c = clamp(texture(t0, vTexcoord).rgb, 0.0, 1.0) * 15.0;\n"
    "    highp float slice = floor(c.b);\n"
    "    highp vec2 uv = vec2((slice * 16.0 + c.r + 0.5) / 256.0, (c.g + 0.5) / 16.0);\n"
    "    highp vec2 next = vec2((min(slice + 1.0, 15.0) * 16.0 + c.r + 0.5) / 256.0, uv.y);\n"
    "    fragColor = vec4(mix(texture(t1, uv).rgb, texture(t1, next).rgb, c.b - slice), 1.0);\n"
    "}\n";

static const char BLOOM_EXTRACT_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform vec4 uBloom;\n"
    "vec3 bright(vec2 uv) {\n"
    "    vec4 t = texture(t0, uv); vec3 color = t.rgb * t.rgb;\n"
    "    float peak = max(color.r, max(color.g, color.b)), lo = min(color.r, min(color.g, color.b));\n"
    "    float p = min(peak, 0.55 * peak + 2.0 * (color.r + color.g + color.b - peak - lo));\n"
    "    return color * (max(p - uBloom.z, 0.0) * t.a / max(peak, 0.0001));\n"
    "}\n"
    "void main() {\n"
    "    vec3 sum = vec3(0.0);\n"
    "    for (int y = 0; y < 4; y++)\n"
    "        for (int x = 0; x < 4; x++)\n"
    "            sum += bright(vTexcoord + uBloom.xy * vec2(float(x * 2 - 3), float(y * 2 - 3)));\n"
    "    fragColor = vec4(sqrt(sum * (0.0078125 / max(1.0 - uBloom.z, 0.0001))), 1.0);\n"
    "}\n";

static const char BLOOM_EXTRACT4_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform vec4 uBloom;\n"
    "vec3 bright(vec2 uv) {\n"
    "    vec4 t = texture(t0, uv); vec3 color = t.rgb * t.rgb;\n"
    "    float peak = max(color.r, max(color.g, color.b)), lo = min(color.r, min(color.g, color.b));\n"
    "    float p = min(peak, 0.55 * peak + 2.0 * (color.r + color.g + color.b - peak - lo));\n"
    "    return color * (max(p - uBloom.z, 0.0) * t.a / max(peak, 0.0001));\n"
    "}\n"
    "void main() {\n"
    "    vec2 stepUV = uBloom.xy;\n"
    "    fragColor = vec4(sqrt((bright(vTexcoord - stepUV) + bright(vTexcoord + stepUV) +\n"
    "        bright(vTexcoord + vec2(stepUV.x, -stepUV.y)) +\n"
    "        bright(vTexcoord + vec2(-stepUV.x, stepUV.y))) * (0.03125 / max(1.0 - uBloom.z, 0.0001))), 1.0);\n"
    "}\n";

static const char BLOOM_BLUR_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform vec4 uBloom;\n"
    "vec3 tap(vec2 uv) { vec3 c = texture(t0, uv).rgb; return c * c; }\n"
    "vec3 line5(vec2 uv, vec2 d) {\n"
    "    return tap(uv) * 0.4216216 + (tap(uv + d) + tap(uv - d)) * 0.2459459 +\n"
    "        (tap(uv + d * 2.0) + tap(uv - d * 2.0)) * 0.0432432;\n"
    "}\n"
    "void main() {\n"
    "    vec2 dx = vec2(uBloom.x, 0.0), dy = vec2(0.0, uBloom.y);\n"
    "    vec3 color = line5(vTexcoord, dx) * 0.4216216 +\n"
    "        (line5(vTexcoord + dy, dx) + line5(vTexcoord - dy, dx)) * 0.2459459 +\n"
    "        (line5(vTexcoord + dy * 2.0, dx) + line5(vTexcoord - dy * 2.0, dx)) * 0.0432432;\n"
    "    fragColor = vec4(sqrt(color), 1.0);\n"
    "}\n";

static const char BLOOM_PRISON_F[] =
    "in highp vec2 vTexcoord;\nuniform sampler2D t0;\nuniform vec4 uBloom;\n"
    "vec3 tap(vec2 uv) { vec3 c = texture(t0, uv).rgb; return c * c; }\n"
    "vec3 line3(vec2 uv, vec2 d) {\n"
    "    return tap(uv) * 0.4216216 + (tap(uv + d) + tap(uv - d)) * 0.2891891;\n"
    "}\n"
    "void main() {\n"
    "    vec2 dx = vec2(uBloom.x * 1.1495327, 0.0), dy = vec2(0.0, uBloom.y * 1.1495327);\n"
    "    vec3 color = line3(vTexcoord, dx) * 0.4216216 +\n"
    "        (line3(vTexcoord + dy, dx) + line3(vTexcoord - dy, dx)) * 0.2891891;\n"
    "    fragColor = vec4(sqrt(color), 1.0);\n"
    "}\n";

static const char BLOOM_COMBINE_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform vec4 uBloom;\n"
    "void main() {\n"
    "    highp vec3 base = texture(t0, vTexcoord).rgb, glow = texture(t2, vTexcoord).rgb * uBloom.rgb;\n"
    "    highp vec3 c = clamp(max(base, glow) + min(base, glow) * 0.414, 0.0, 1.0) * 15.0;\n"
    "    highp float slice = floor(c.b);\n"
    "    highp vec2 uv = vec2((slice * 16.0 + c.r + 0.5) / 256.0, (c.g + 0.5) / 16.0);\n"
    "    highp vec2 next = vec2((min(slice + 1.0, 15.0) * 16.0 + c.r + 0.5) / 256.0, uv.y);\n"
    "    fragColor = vec4(mix(texture(t1, uv).rgb, texture(t1, next).rgb, c.b - slice), 1.0);\n"
    "}\n";

/* MN_OverlayColo00_INST: keep the near tint through depth 2000. */
static const char COLO_GRADE_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform highp sampler2D t3;\n"
    "uniform highp vec4 uColo;\n"
    "void main() {\n"
    "    vec3 base = texture(t0, vTexcoord).rgb;\n"
    "    vec3 glow = texture(t2, vTexcoord).rgb * uColo.rgb;\n"
    "    vec3 c = clamp(max(base, glow) + min(base, glow) * 0.414, 0.0, 1.0) * 15.0;\n"
    "    float slice = floor(c.b);\n"
    "    vec2 uv = vec2((slice * 16.0 + c.r + 0.5) / 256.0, (c.g + 0.5) / 16.0);\n"
    "    vec2 next = vec2((min(slice + 1.0, 15.0) * 16.0 + c.r + 0.5) / 256.0, uv.y);\n"
    "    vec3 graded = mix(texture(t1, uv).rgb, texture(t1, next).rgb, c.b - slice);\n"
    "    highp float depth = texture(t3, vTexcoord).r;\n"
    "    float weight = max(0.0, uColo.w / max(uColo.w, depth * 4000.0) - 0.5);\n"
    "    vec3 tint = mix(vec3(0.141513, 0.353933, 0.205205), vec3(0.567416, 0.338673, 0.464736) * 1.2, weight);\n"
    "    vec3 overlay = mix(2.0 * graded * tint, 1.0 - 2.0 * (1.0 - graded) * (1.0 - tint), step(0.5, graded));\n"
    "    fragColor = vec4(mix(graded, overlay, 0.8), 1.0);\n"
    "}\n";

static const char BLOOM_PLAIN_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t2;\n"
    "uniform vec4 uBloom;\n"
    "void main() {\n"
    "    vec3 base = texture(t0, vTexcoord).rgb, glow = texture(t2, vTexcoord).rgb * uBloom.rgb;\n"
    "    fragColor = vec4(max(base, glow) + min(base, glow) * 0.414, 1.0);\n"
    "}\n";

static const char FX_XELL_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aColor;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uBeam;\n"
    "out vec2 vFirst;\n"
    "out vec2 vSecond;\n"
    "out vec2 vThird;\n"
    "out vec3 vColor;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vFirst = aTexcoord * 24.0 + uBeam.x * vec2(0.5, 0.5);\n"
    "    vSecond = aTexcoord * 18.0 + uBeam.x * vec2(0.1, 0.5);\n"
    "    vThird = aTexcoord * vec2(8.0, 10.0) + uBeam.x * vec2(0.3, 1.0);\n"
    "    vColor = 2.0 * sqrt(max(aColor.rgb * aColor.a, 0.0));\n"
    "    FINISH;\n"
    "}\n";

static const char FX_XELL_F[] =
    "in highp vec2 vFirst;\n"
    "in highp vec2 vSecond;\n"
    "in highp vec2 vThird;\n"
    "in vec3 vColor;\n"
    "uniform sampler2D t0;\n"
    "void main() {\n"
    "    float first = texture(t0, vFirst).g;\n"
    "    vec2 second = texture(t0, vSecond).gb;\n"
    "    float third = texture(t0, vThird).r;\n"
    "    fragColor = vec4(pow(max(first * second.x * second.y * third, 0.0001), 1.1) * vColor, 0.0);\n"
    "}\n";

/* bs20_laser_m: core to rim by 1 - N.V, plus the rim colour times two scrolling samples; opaque. */
static const char FX_RAY_BEAM_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec4 vColor, vColor2;\n"
    "uniform sampler2D t0;\n"
    "uniform highp vec4 uBeam;\n"
    "void main() {\n"
    "    highp vec3 eye = vColor2.rgb * 2.0 - 1.0;\n"
    "    highp float edge = 1.0 - max(0.0, eye.z * inversesqrt(max(dot(eye, eye), 0.000001)));\n"
    "    highp vec2 first = vTexcoord * vec2(4.0, 10.0) + vec2(0.0, uBeam.x * 5.0) - 0.5;\n"
    "    highp vec2 second = vTexcoord * vec2(3.0, 4.0) + vec2(0.0, uBeam.x * 3.0) - 0.5;\n"
    "    float detail = texture(t0, vec2(-first.y, first.x) + 0.5).r * texture(t0, vec2(-second.y, second.x) + 0.5).r;\n"
    "    vec3 rim = vColor.rgb * 4.0;\n"
    "    vec3 rgb = mix(vec3(1.0, vColor.a, 0.0), rim, edge) + pow(max(detail, 0.0001), 2.2) * rim;\n"
    "    fragColor = vec4(pow(clamp(rgb, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);\n"
    "}\n";

/* pl03_BSend_m: fire.g * fire.r * gradation.r, decoded, times the particle colour; encoded like FX_XELL_F. */
static const char FX_RAY_SPACE_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aColor;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uBeam;\n"
    "out vec2 vFirst;\n"
    "out vec2 vSecond;\n"
    "out vec2 vThird;\n"
    "out vec3 vColor;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vFirst = aTexcoord * vec2(9.0, 5.0) + uBeam.x * vec2(0.02, -0.4);\n"
    "    vSecond = aTexcoord * vec2(10.0, 8.0) + uBeam.x * vec2(-0.25, 0.02);\n"
    "    vThird = aTexcoord * vec2(1.0, 0.8);\n"
    "    vColor = 2.0 * sqrt(max(aColor.rgb * aColor.a, 0.0));\n"
    "    FINISH;\n"
    "}\n";

static const char FX_RAY_SPACE_F[] =
    "in highp vec2 vFirst;\n"
    "in highp vec2 vSecond;\n"
    "in highp vec2 vThird;\n"
    "in vec3 vColor;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "void main() {\n"
    "    float fire = texture(t0, vFirst).g * texture(t0, vSecond).r;\n"
    "    float shade = texture(t1, vThird).r;\n"
    "    fragColor = vec4(pow(max(fire * shade, 0.0001), 1.1) * vColor, 0.0);\n"
    "}\n";

static const char FX_ELECTRIC_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aColor;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uBeam;\n"
    "out vec2 vTexcoord;\n"
    "out vec3 vColor;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = vec2(aTexcoord.x, aTexcoord.y + uBeam.x);\n"
    "    vColor = aColor.rgb * 5.656854249;\n"
    "    FINISH;\n"
    "}\n";

static const char FX_ELECTRIC_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec3 vColor;\n"
    "uniform sampler2D t0;\n"
    "void main() {\n"
    "    float s = texture(t0, vTexcoord).r;\n"
    "    fragColor = vec4(s * vColor, 0.0);\n"
    "}\n";

static const char FX_ELECTRIC_GLOW_F[] =
    "in highp vec2 vTexcoord;\n"
    "in vec3 vColor;\n"
    "uniform sampler2D t0;\n"
    "void main() {\n"
    "    float s = texture(t0, vTexcoord).r;\n"
    "    fragColor = vec4(s * vColor * 0.35355339, 0.0);\n"
    "}\n";

static const char FX_PYRO_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aColor;\n"
    "uniform mat4 wvp;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vDetail;\n"
    "out vec2 vShifted;\n"
    "out vec4 vColor;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vDetail = aTexcoord * 3.0;\n"
    "    vec2 c = aTexcoord - 0.5;\n"
    "    vShifted = vec2(dot(vec2(0.995004, -0.099833), c), dot(vec2(0.099833, 0.995004), c)) + 0.5;\n"
    "    vColor = aColor;\n"
    "    FINISH;\n"
    "}\n";

static const char FX_PYRO_F[] =
    "in highp vec2 vTexcoord;\n"
    "in highp vec2 vDetail;\n"
    "in highp vec2 vShifted;\n"
    "in vec4 vColor;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform vec4 uCoverage;\n"
    "void main() {\n"
    "    float shape = pow(max(texture(t0, vTexcoord).r, 0.0001), 2.2);\n"
    "    float detail = pow(max(texture(t1, vDetail).r * texture(t1, vTexcoord).r, 0.0001), 2.2);\n"
    "    if (shape * vColor.a < detail) discard;\n"
    "    float shifted = pow(max(texture(t0, vShifted).r, 0.0001), 2.2);\n"
    "    float light = ceil((shifted + detail) * shape * 150.0) / 60.0;\n"
    "    vec3 o = pow(max(vColor.rgb * 1.6 * light, 0.0001), vec3(1.0 / 2.2)) * uCoverage.x;\n"
    "    fragColor = vec4(o, max(o.r, max(o.g, o.b)));\n"
    "}\n";

/* lit_f / lit_masked_f / lit_fog_f with the projectile lights in the same draw (see shaders_vita.c). */
#define LIT_DYN_UNIFORMS "uniform vec4 uTint;\nuniform highp vec4 uEye;\nuniform vec4 uFog;\n"
#define LIT_DYN4_UNIFORMS                                                                                       \
    "uniform highp vec4 uLight0;\nuniform highp vec4 uLight1;\nuniform highp vec4 uLight2;\nuniform highp vec4 uLight3;\n" \
    "uniform highp vec4 uColor0;\nuniform highp vec4 uColor1;\nuniform highp vec4 uColor2;\nuniform highp vec4 uColor3;\n"
#define LIT_DYN1_UNIFORMS "uniform highp vec4 uLight0;\nuniform highp vec4 uColor0;\n"
#define LIT_DYN4_ADD                                                                                            \
    "    highp vec3 n = cross(dFdx(vWorld), dFdy(vWorld));\n"                                                 \
    "    highp float f = dot(n, uEye.xyz - vWorld) < 0.0 ? -1.0 : 1.0;\n"                                      \
    "    highp vec3 L0 = uLight0.xyz - vWorld, L1 = uLight1.xyz - vWorld, L2 = uLight2.xyz - vWorld,\n"         \
    "               L3 = uLight3.xyz - vWorld;\n"                                                             \
    "    highp vec4 d2 = vec4(dot(L0, L0), dot(L1, L1), dot(L2, L2), dot(L3, L3));\n"                         \
    "    highp vec4 a = saturate(1.0 - d2 * vec4(uLight0.w, uLight1.w, uLight2.w, uLight3.w));\n"              \
    "    highp vec4 nl = saturate(vec4(dot(n, L0), dot(n, L1), dot(n, L2), dot(n, L3)) * f *\n"                 \
    "                             inversesqrt(max(d2 * dot(n, n), 1e-12)));\n"                                \
    "    highp vec4 w = a * a * nl;\n"                                                                       \
    "    highp vec3 add = uColor0.rgb * w.x + uColor1.rgb * w.y + uColor2.rgb * w.z + uColor3.rgb * w.w;\n"
#define LIT_DYN1_ADD                                                                                            \
    "    highp vec3 n = cross(dFdx(vWorld), dFdy(vWorld));\n"                                                 \
    "    highp vec3 L = uLight0.xyz - vWorld;\n"                                                              \
    "    highp float d2 = dot(L, L);\n"                                                                       \
    "    highp float a = saturate(1.0 - d2 * uLight0.w);\n"                                                   \
    "    highp float nl = dot(n, L);\n"                                                                       \
    "    if (dot(n, uEye.xyz - vWorld) < 0.0) nl = -nl;\n"                                                    \
    "    highp vec3 add = uColor0.rgb * (a * a * saturate(nl * inversesqrt(max(d2 * dot(n, n), 1e-12))));\n"
#define LIT_DYN_OUT                                                                                             \
    "    vec3 m = texture(t1, vLightcoord).rgb * uTint.rgb;\n"                                                \
    "    vec3 l = c.rgb * c.rgb * (m * m + add);\n"                                                            \
    "    fragColor = vec4(sqrt(l * uFog.a + uFog.rgb), uTint.a);\n"

static const char LIT_DYN4_F[] =
    SPOT_VARYINGS LIT_DYN4_UNIFORMS LIT_DYN_UNIFORMS "void main() {\n    vec4 c = texture(t0, vTexcoord);\n"
    LIT_DYN4_ADD LIT_DYN_OUT "}\n";
static const char LIT_DYN4_MASKED_F[] =
    SPOT_VARYINGS LIT_DYN4_UNIFORMS LIT_DYN_UNIFORMS "void main() {\n    vec4 c = texture(t0, vTexcoord);\n"
    "    if (c.a < 0.5) discard;\n" LIT_DYN4_ADD LIT_DYN_OUT "}\n";
static const char LIT_DYN1_F[] =
    SPOT_VARYINGS LIT_DYN1_UNIFORMS LIT_DYN_UNIFORMS "void main() {\n    vec4 c = texture(t0, vTexcoord);\n"
    LIT_DYN1_ADD LIT_DYN_OUT "}\n";
static const char LIT_DYN1_MASKED_F[] =
    SPOT_VARYINGS LIT_DYN1_UNIFORMS LIT_DYN_UNIFORMS "void main() {\n    vec4 c = texture(t0, vTexcoord);\n"
    "    if (c.a < 0.5) discard;\n" LIT_DYN1_ADD LIT_DYN_OUT "}\n";

static const char PRISON_V[] =
    "in vec3 aPosition;\nin vec2 aTexcoord;\nin vec2 aLightcoord;\nin vec4 aNormal;\n"
    "uniform mat4 wvp;\nuniform highp vec4 uOrigin;\nuniform highp vec4 uLight0;\n"
    "uniform highp vec4 uColor0;\nuniform highp vec4 uEye;\n"
    "out vec2 vTexcoord;\nout vec2 vLightcoord;\nout vec3 vEnergy;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord; vLightcoord = aLightcoord;\n"
    "    highp vec3 p = aPosition - uOrigin.xyz, n = aNormal.xyz * 255.0 - 128.0;\n"
    "    highp vec3 L = uLight0.xyz - p;\n"
    "    highp float d2 = dot(L, L), a = clamp(1.0 - d2 * uLight0.w, 0.0, 1.0);\n"
    "    highp float f = dot(n, uEye.xyz - p) < 0.0 ? -1.0 : 1.0;\n"
    "    highp float nl = clamp(dot(n, L) * f * inversesqrt(max(d2 * dot(n, n), 1e-12)), 0.0, 1.0);\n"
    "    vEnergy = uColor0.rgb * (a * a * nl);\n"
    "    FINISH;\n"
    "}\n";
#define PRISON_F_SOURCE(ALPHA_TEST) \
    VARYINGS_LIT "in vec3 vEnergy;\nuniform sampler2D t0;\nuniform sampler2D t1;\n" \
    "uniform vec4 uTint;\nuniform vec4 uFog;\n" \
    "void main() {\n    vec4 c = texture(t0, vTexcoord);\n" ALPHA_TEST \
    "    vec3 add = vEnergy;\n" LIT_DYN_OUT "}\n"
static const char PRISON_F[] = PRISON_F_SOURCE("");
static const char PRISON_MASKED_F[] = PRISON_F_SOURCE("    if (c.a < 0.5) discard;\n");

/* sun_f with the projectile lights in the same draw (see shaders_vita.c). */
static const char SUN_SPOT_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec2 aLightcoord;\n"
    "in vec4 aSun;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uOrigin;\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vLightcoord;\n"
    "out vec2 vShadow;\n"
    "out float vNdl;\n"
    "out vec3 vWorld;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "    vShadow = aSun.xy;\n"
    "    vNdl = aSun.z;\n"
    "    vWorld = aPosition - uOrigin.xyz;\n"
    "    FINISH;\n"
    "}\n";
#define SUN_DYN_HEAD SUN_SIGNATURE "in highp vec3 vWorld;\nuniform highp vec4 uEye;\n"
#define SUN_DYN_OUT "    fragColor = vec4(c.rgb * sqrt(l + add), 0.0);\n"
static const char SUN_DYN4_F[] =
    SUN_DYN_HEAD LIT_DYN4_UNIFORMS "void main() {\n    vec4 c = texture(t0, vTexcoord);\n" SUN_LIGHT LIT_DYN4_ADD
    SUN_DYN_OUT "}\n";
static const char SUN_DYN4_MASKED_F[] =
    SUN_DYN_HEAD LIT_DYN4_UNIFORMS "void main() {\n    vec4 c = texture(t0, vTexcoord);\n    if (c.a < 0.5) discard;\n"
    SUN_LIGHT LIT_DYN4_ADD SUN_DYN_OUT "}\n";
static const char SUN_DYN1_F[] =
    SUN_DYN_HEAD LIT_DYN1_UNIFORMS "void main() {\n    vec4 c = texture(t0, vTexcoord);\n" SUN_LIGHT LIT_DYN1_ADD
    SUN_DYN_OUT "}\n";
static const char SUN_DYN1_MASKED_F[] =
    SUN_DYN_HEAD LIT_DYN1_UNIFORMS "void main() {\n    vec4 c = texture(t0, vTexcoord);\n    if (c.a < 0.5) discard;\n"
    SUN_LIGHT LIT_DYN1_ADD SUN_DYN_OUT "}\n";

static const char RAY_WATER_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aLightcoord;\n"
    "uniform mat4 wvp;\n"
    "out highp vec3 vProjected, vPosition;\n"
    "out highp vec2 vMesh;\n"
    "void main() {\n"
    "    gl_Position = wvp * vec4(aPosition, 1.0);\n"
    "    vProjected = gl_Position.xyw;\n"
    "    vPosition = aPosition;\n"
    "    vMesh = aLightcoord;\n"
    "    FINISH;\n"
    "}\n";

/* M_RAY_Water00 base and directional specular. The cook's separate distortion pass and
   renderer ambient override are not part of this material pass. */
static const char RAY_WATER_F[] =
    "in highp vec3 vProjected, vPosition;\n"
    "in highp vec2 vMesh;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform sampler2D t3;\n"
    "uniform highp sampler2D t4;\n"
    "uniform highp vec4 uWater;\n"
    "uniform highp vec4 uWaterEye;\n"
    "vec3 normalAt(highp vec2 uv) { return texture(t1, uv).rgb * 2.0 - 1.0; }\n"
    "void main() {\n"
    "    highp vec2 screen = vProjected.xy / vProjected.z * vec2(0.5, -0.5) + 0.5;\n"
    "    highp float t = uWater.x;\n"
    "    vec3 normal = normalAt(vMesh * vec2(-2.0, 2.0) + vec2(0.10, -0.11) * t)\n"
    "                * normalAt(vMesh + vec2(-0.03, -0.01) * t)\n"
    "                * normalAt(vMesh + vec2(0.05, -0.05) * t);\n"
    "    const float wave = 0.8;\n"
    "    vec2 offset = clamp(normal.xy * (1.0 - wave), 0.0, 1.0) * (1.0 - texture(t2, screen).r);\n"
    "    vec3 reflected = texture(t3, screen + offset).rgb;\n"
    "    ivec2 pixel = ivec2(gl_FragCoord.xy);\n"
    "    highp float depth = texelFetch(t4, pixel, 0).r;\n"
    "    highp float waterW = 1.0 / gl_FragCoord.w;\n"
    "    float weight = depth > 0.0 ? clamp((uWaterEye.w / depth - waterW) / 256.0, 0.7, 1.0) : 1.0;\n"
    "    vec3 scene = texelFetch(t0, pixel, 0).rgb;\n"
    "    vec3 base = mix(scene, vec3(0.02247, 0.00493, 0.00152), weight) + reflected;\n"
    "    // Foreground receiver tangents align with world XYZ; L is DirectionalLight_2_LC.\n"
    "    vec3 n = normalize(mix(normal, vec3(0.0, 0.0, 1.0), wave));\n"
    "    vec3 v = normalize(uWaterEye.xyz - vPosition);\n"
    "    float specular = pow(max(dot(reflect(-v, n), vec3(-0.755222, 0.193180, 0.626356)), 0.0), 20.0);\n"
    "    vec3 highlight = specular * vec3(0.04909, 0.13087, 0.13483) * vec3(0.31270, 0.40000, 0.39313);\n"
    "    fragColor = vec4(base + highlight, weight);\n"
    "}\n";

/* Approximate M_MN_Water00's separate, depth-faded distortion pass. Scene snapshots use GL window coordinates. */
static const char WWB_REFRACT_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform highp sampler2D t1;\n"
    "uniform highp vec4 uRefract;\n"
    "vec3 behindWater(highp vec2 uv, highp vec2 original) {\n"
    "    if (texture(t1, uv).r > gl_FragCoord.z) uv = original;\n"
    "    return texture(t0, uv).rgb;\n"
    "}\n"
    "void main() {\n"
    "    highp vec2 pixel = 1.0 / vec2(textureSize(t0, 0));\n"
    "    highp vec2 screen = gl_FragCoord.xy * pixel;\n"
    "    highp float depth = texelFetch(t1, ivec2(gl_FragCoord.xy), 0).r;\n"
    "    highp float distanceBehind = uRefract.y / max(depth, 1e-6) - 1.0 / gl_FragCoord.w;\n"
    "    float strength = uRefract.z * smoothstep(0.0, 400.0, distanceBehind);\n"
    "    highp vec2 p = vTexcoord * 6.2831853;\n"
    "    highp float t = uRefract.x;\n"
    "    vec2 wave = vec2(sin(5.0 * p.y + p.x + 2.0 * t + 1.2 * sin(2.0 * p.x - p.y - t)),\n"
    "                     sin(4.0 * p.x - p.y - t + 1.3 * sin(p.x + 3.0 * p.y + t)));\n"
    "    wave += 0.32 * vec2(sin(9.0 * p.y - 2.0 * p.x - 3.0 * t), cos(7.0 * p.x + 3.0 * p.y + 2.0 * t));\n"
    "    highp vec2 warped = screen + strength * wave * vec2(6.5 / 960.0, 3.5 / 544.0);\n"
    "    highp vec2 blur = strength * vec2(1.35 / 960.0, 0.95 / 544.0);\n"
    "    vec3 c = behindWater(warped, screen) * 0.5;\n"
    "    c += 0.25 * (behindWater(warped + blur, screen) + behindWater(warped - blur, screen));\n"
    "    fragColor = vec4(c, 1.0);\n"
    "}\n";

/* Ray monitors: t0 picture, t1 scan, t2 mask (02) or wave, t3 mask (03) or noise (04).
   uRayMonitor: game time, mode (2/3/4 noise/5 Dr. White), picture V scale and pan. */
static const char RAY_MONITOR_F[] =
    "in highp vec2 vTexcoord;\n"
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform sampler2D t2;\n"
    "uniform sampler2D t3;\n"
    "uniform highp vec4 uRayMonitor;\n"
    "vec3 monitorLinear(vec3 c) {\n"
    "    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));\n"
    "}\n"
    "void main() {\n"
    "    highp vec2 uv = vTexcoord;\n"
    "    highp float t = uRayMonitor.x, mode = uRayMonitor.y;\n"
    "    highp vec2 scanUV = mode < 2.5 ? uv * vec2(1.0, 2.0) + vec2(0.0, fract(-t))\n"
    "                                  : uv * 1.5 + vec2(0.0, fract(-0.5 * t));\n"
    "    vec3 screen;\n"
    "    if (mode < 2.5) {\n"
    "        screen = monitorLinear(texture(t0, uv).rgb) * monitorLinear(texture(t2, uv).rgb);\n"
    "    } else if (mode < 3.5) {\n"
    "        vec2 a = monitorLinear(texture(t2, uv + vec2(0.0, 0.10) * t).rgb).rg;\n"
    "        vec2 b = monitorLinear(texture(t2, uv + vec2(0.10, 0.15) * t).rgb).rg;\n"
    "        screen = monitorLinear(texture(t0, uv + cos(0.31415927 * a * b)).rgb)\n"
    "               * monitorLinear(texture(t3, uv).rgb);\n"
    "    } else if (mode < 4.5) {\n"
    "        vec3 a = monitorLinear(texture(t3, uv + vec2(4.0, 1.0) * t).rgb);\n"
    "        vec3 b = monitorLinear(texture(t3, uv * 2.5 + vec2(-1.0, 6.0) * t).rgb);\n"
    "        screen = vec3(dot(a + b, vec3(0.3, 0.59, 0.11)));\n"
    "    } else {\n"
    "        vec2 a = monitorLinear(texture(t2, uv * 0.2 + vec2(0.0, 0.05) * t).rgb).rg;\n"
    "        vec2 b = monitorLinear(texture(t2, uv * 0.2 + vec2(0.05, 0.20) * t).rgb).rg;\n"
    "        highp vec2 pictureUV = uv * vec2(1.0, uRayMonitor.z) + cos(1.25663706 * a * b);\n"
    "        screen = monitorLinear(texture(t0, pictureUV + vec2(0.0, uRayMonitor.w)).rgb);\n"
    "    }\n"
    "    vec3 emissive = screen * 1.5 * monitorLinear(texture(t1, scanUV).rgb);\n"
    "    fragColor = vec4(pow(clamp(emissive, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);\n"
    "}\n";

#define TRINITY_FAST_SHADER 113
#define SHADER_COUNT (TRINITY_FAST_SHADER + TRINITY_FAST_PROGRAMS)

static const char CHAR_SKIN_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aBones;\n"
    "in vec4 aWeights;\n"
    "in vec4 aNormal;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uLight;\n"
    "uniform vec4 uEye;\n"
    "uniform vec4 uMouth;\n"
    "uniform vec4 uBones[384];\n"
    "out vec2 vTexcoord;\n"
    "out vec2 vLightcoord;\n"
    "void main() {\n"
    "    ivec4 b = ivec4(floor(aBones * 3.0 + 0.5));\n"
    "    vec4 r0 = uBones[b.x], r1 = uBones[b.x + 1], r2 = uBones[b.x + 2];\n"
    "    if (aWeights.y > 0.0) {\n"
    "        r0 = r0 * aWeights.x + uBones[b.y] * aWeights.y + uBones[b.z] * aWeights.z + uBones[b.w] * aWeights.w;\n"
    "        r1 = r1 * aWeights.x + uBones[b.y + 1] * aWeights.y + uBones[b.z + 1] * aWeights.z + uBones[b.w + 1] * aWeights.w;\n"
    "        r2 = r2 * aWeights.x + uBones[b.y + 2] * aWeights.y + uBones[b.z + 2] * aWeights.z + uBones[b.w + 2] * aWeights.w;\n"
    "    } else {\n"
    "        r0 *= aWeights.x; r1 *= aWeights.x; r2 *= aWeights.x;\n"
    "    }\n"
    "    vec4 p = vec4(aPosition, 1.0);\n"
    "    vec3 world = vec3(dot(r0, p), dot(r1, p), dot(r2, p));\n"
    "    gl_Position = wvp * vec4(world, 1.0);\n"
    "    vTexcoord = vec2(aTexcoord.x, aTexcoord.y + (aNormal.w > 0.75 ? uEye.w : aNormal.w > 0.25 ? uMouth.x : 0.0));\n"
    "    vec3 nb = aNormal.xyz * 255.0 - 128.0;\n"
    "    vec3 n = vec3(dot(r0.xyz, nb), dot(r1.xyz, nb), dot(r2.xyz, nb));\n"
    "    vec3 d = uEye.xyz - world;\n"
    "    float inv = inversesqrt(max(dot(n, n), 1e-20));\n"
    "    float ndl = clamp(dot(n, uLight.xyz) * inv, -1.0, 1.0);\n"
    "    float ndv = clamp(dot(n, d) * inv * inversesqrt(max(dot(d, d), 1e-20)), 0.0, 1.0);\n"
    "    vLightcoord = uLight.w > 0.5 ? vec2(0.5 + ndl * 0.4921875, 0.015625 + ndv * 0.96875) : vec2(0.5, 0.5);\n"
    "    FINISH;\n"
    "}\n";
/* Keep trinity_skin_v and char_solid_f in step with shaders_vita.c; the Trinity statements are shared. */
static const char TRINITY_SKIN_V[] =
    "in vec3 aPosition;\n"
    "in vec2 aTexcoord;\n"
    "in vec4 aBones;\n"
    "in vec4 aWeights;\n"
    "in vec4 aNormal;\n"
    "uniform mat4 wvp;\n"
    "uniform vec4 uEye;\n"
    "uniform vec4 uScrollA;\n"
    "uniform vec4 uScrollB;\n"
    "uniform vec4 uScrollC;\n"
    "uniform vec4 uBones[384];\n"
    "out vec2 vTexcoord, vScroll0, vScroll1, vScroll2, vScroll3, vScroll4, vScroll5;\n"
    "out float vFacing;\n"
    "void main() {\n"
    "    ivec4 b = ivec4(floor(aBones * 3.0 + 0.5));\n"
    "    vec4 r0 = uBones[b.x], r1 = uBones[b.x + 1], r2 = uBones[b.x + 2];\n"
    "    if (aWeights.y > 0.0) {\n"
    "        r0 = r0 * aWeights.x + uBones[b.y] * aWeights.y + uBones[b.z] * aWeights.z + uBones[b.w] * aWeights.w;\n"
    "        r1 = r1 * aWeights.x + uBones[b.y + 1] * aWeights.y + uBones[b.z + 1] * aWeights.z + uBones[b.w + 1] * aWeights.w;\n"
    "        r2 = r2 * aWeights.x + uBones[b.y + 2] * aWeights.y + uBones[b.z + 2] * aWeights.z + uBones[b.w + 2] * aWeights.w;\n"
    "    } else {\n"
    "        r0 *= aWeights.x; r1 *= aWeights.x; r2 *= aWeights.x;\n"
    "    }\n"
    "    vec4 p = vec4(aPosition, 1.0);\n"
    "    vec3 world = vec3(dot(r0, p), dot(r1, p), dot(r2, p));\n"
    "    vec3 nb = aNormal.xyz * 255.0 - 128.0;\n"
    "    vec3 n = vec3(dot(r0.xyz, nb), dot(r1.xyz, nb), dot(r2.xyz, nb));\n"
    "    vec3 d = uEye.xyz - world;\n"
    "    gl_Position = wvp * vec4(world, 1.0);\n"
    "    vFacing = clamp(dot(n, d) * inversesqrt(max(dot(n, n), 1e-20)) * inversesqrt(max(dot(d, d), 1e-20)), 0.0, 1.0);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vScroll0 = aTexcoord + uScrollA.xy; vScroll1 = aTexcoord + uScrollA.zw;\n"
    "    vScroll2 = aTexcoord + uScrollB.xy; vScroll3 = aTexcoord + uScrollB.zw;\n"
    "    vScroll4 = aTexcoord + uScrollC.xy; vScroll5 = aTexcoord + uScrollC.zw;\n"
    "    FINISH;\n"
    "}\n";

#define SL_H "float"
#define SL_H2 "vec2"
#define SL_H3 "vec3"
#define SL_H4 "vec4"
#define SL_F2 "vec2"
#define SL_TEX "texture"
#define SL_MIX "mix"
#define SL_N(x) #x
#define SL_OUT(rgb) "    fragColor = vec4(sqrt(" rgb ") * uTint.rgb, 1.0);\n"
#define TRINITY_FAST_SOURCE(name, statements)                                                    \
    static const char name##_source[] =                                                          \
        "in highp vec2 vTexcoord, vScroll0, vScroll1, vScroll2, vScroll3, vScroll4, vScroll5;\n" \
        "in float vFacing;\n"                                                                    \
        "uniform sampler2D t0;\nuniform sampler2D t1;\nuniform sampler2D t2;\n"                  \
        "uniform sampler2D t3;\nuniform sampler2D t4;\nuniform sampler2D t5;\n"                  \
        "uniform sampler2D t6;\nuniform vec4 uTint;\n"                                           \
        "void main() {\n" statements "}\n";
TRINITY_FAST_LIST(TRINITY_FAST_SOURCE)

static const char CHAR_SOLID_F[] =
    VARYINGS_LIT
    "uniform sampler2D t0;\n"
    "uniform sampler2D t1;\n"
    "uniform vec4 uRim;\n"
    "uniform vec4 uTint;\n"
    "uniform vec4 uPhoton;\n"
    "void main() {\n"
    "    vec4 c = texture(t0, vTexcoord);\n"
    "    vec4 l = texture(t1, vLightcoord);\n"
    "    vec3 p = (2.0 - 2.0 * c.a) * uPhoton.rgb;\n"
    "    vec3 lin = c.rgb * c.rgb * l.rgb * 2.0 + l.a * uRim.rgb * sqrt(c.rgb) + p;\n"
    "    fragColor = vec4(sqrt(lin) * uTint.rgb, " EMISSION_SHARE("p", "lin") ");\n"
    "}\n";

static const char HUD_AURORA_F[] =
    "in highp vec2 vTexcoord;\nuniform vec4 uAurora;\n"
    HUD_AURORA_GLSL
    "void main() { fragColor = vec4(hud_aurora(vTexcoord, uAurora.x, uAurora.y), 0.0); }\n";

static const SceGxmProgram SHADERS[SHADER_COUNT] = {
    {"lit_v", LIT_V, 0}, {"lit_f", LIT_F, 1}, {"lit_masked_f", LIT_MASKED_F, 1}, {"tint_masked_f", TINT_MASKED_F, 1},
    {"particle_v", PARTICLE_V, 0}, {"particle_f", PARTICLE_F, 1}, {"sun_uv_v", SUN_V, 0}, {"sun_fast_f", SUN_F, 1},
    {"sun_fast_masked_f", SUN_MASKED_F, 1}, {"roof_v", ROOF_V, 0}, {"roof_fast_f", ROOF_F, 1},
    {"fx_flame_v", FX_FLAME_V, 0}, {"fx_flame_edge_f", FX_FLAME_F, 1}, {"fx_smoke_pack_f", FX_SMOKE_F, 1},
    {"sky_fast_f", SKY_F, 1}, {"led_f", LED_F, 1}, {"holo_fast_f", HOLO_F, 1}, {"spot_local_v", SPOT_V, 0},
    {"spot_fold_f", SPOT_F, 1}, {"sky_far_v", SKY_V, 0}, {"fx_smoke_pack_v", FX_SMOKE_V, 0}, {"char_clip_f", CHAR_F, 1},
    {"ray_cloak_f", RAY_CLOAK_F, 1},
    {"monitor_v", MONITOR_V, 0}, {"monitor_news_f", MONITOR_NEWS_F, 1}, {"monitor_plain_f", MONITOR_PLAIN_F, 1},
    {"fx_explosion_sqv_f", FX_EXPLOSION_F, 1}, {"sun_emissive_f", SUN_EMISSIVE_F, 1},
    {"lit_emissive_f", LIT_EMISSIVE_F, 1}, {"fx_beam_hdr_f", FX_BEAM_F, 1}, {"lab_surface_f", LAB_F, 1},
    {"spot2_vtx_f", SPOT2_F, 1}, {"uv_affine_v", BELT_V, 0}, {"char_glass_f", CHAR_GLASS_F, 1}, {"sky01_far_v", SKY01_V, 0},
    {"sky01_disc_f", SKY01_F, 1}, {"fog_sheet_f", FOG_F, 1}, {"dyn4_fold_f", DYN4_F, 1},
    {"energy_flow3_f", ENERGY_F, 1}, {"pipe_glow_f", PIPE_GLOW_F, 1}, {"dyn1_f", DYN1_F, 1},
    {"fx_fire_f", FX_FIRE_F, 1}, {"char_skin_face_v", CHAR_SKIN_V, 0}, {"lit_fog_f", LIT_FOG_F, 1},
    {"lit_fog_masked_f", LIT_FOG_MASKED_F, 1}, {"lit_fog_emissive_f", LIT_FOG_EMISSIVE_F, 1},
    {"fog_sheet_v", FOG_V, 0}, {"stage_grade_f", GRADE_F, 1},
    {"bloom_extract_spread2_f", BLOOM_EXTRACT_F, 1}, {"bloom_blur5_f", BLOOM_BLUR_F, 1},
    {"bloom_combine_amb_f", BLOOM_COMBINE_F, 1}, {"fx_xell_uv_f", FX_XELL_F, 1}, {"fx_xell_v", FX_XELL_V, 0},
    {"spot2_vtx_v", SPOT2_V, 0}, {"fx_electric_hdr_v", FX_ELECTRIC_V, 0}, {"fx_electric_hdr_f", FX_ELECTRIC_F, 1},
    {"fx_pyro_v", FX_PYRO_V, 0}, {"fx_pyro_f", FX_PYRO_F, 1}, {"fx_electric_bloom_f", FX_ELECTRIC_GLOW_F, 1},
    {"bloom_plain_amb_f", BLOOM_PLAIN_F, 1}, {"bloom_extract4_spread2_f", BLOOM_EXTRACT4_F, 1}, {"lit_dyn4_f", LIT_DYN4_F, 1},
    {"lit_dyn4_masked_f", LIT_DYN4_MASKED_F, 1}, {"lit_dyn1_f", LIT_DYN1_F, 1},
    {"lit_dyn1_masked_f", LIT_DYN1_MASKED_F, 1}, {"sun_spot_v", SUN_SPOT_V, 0}, {"sun_dyn4_f", SUN_DYN4_F, 1},
    {"sun_dyn4_masked_f", SUN_DYN4_MASKED_F, 1}, {"sun_dyn1_f", SUN_DYN1_F, 1},
    {"sun_dyn1_masked_f", SUN_DYN1_MASKED_F, 1}, {"hud_aurora_f", HUD_AURORA_F, 1},
    {"dyn4_opaque_f", DYN4_OPAQUE_F, 1}, {"dyn1_opaque_f", DYN1_OPAQUE_F, 1},
    {"dyn2_opaque_f", DYN2_OPAQUE_F, 1}, {"dyn2_masked_f", DYN2_MASKED_F, 1},
    {"prison_vertex_v", PRISON_V, 0}, {"prison_vertex_f", PRISON_F, 1},
    {"prison_vertex_masked_f", PRISON_MASKED_F, 1}, {"bloom_prison9_f", BLOOM_PRISON_F, 1},
    {"ray_water_v", RAY_WATER_V, 0}, {"ray_water_f", RAY_WATER_F, 1}, {"fx_ray_wave_f", FX_RAY_WAVE_F, 1},
    {"ray_monitor_f", RAY_MONITOR_F, 1}, {"ray_helmet_cutout_f", RAY_HELMET_F, 1}, {"fx_ray_ice_f", FX_RAY_ICE_F, 1},
    {"fx_ray_cloak_flash_f", FX_RAY_CLOAK_FLASH_F, 1}, {"fx_updraft_f", FX_UPDRAFT_F, 1},
    {"colo_grade_f", COLO_GRADE_F, 1}, {"trinity_f", TRINITY_F, 1}, {"fx_trinity_xel_f", FX_TRINITY_XEL_F, 1},
    {"colo_backdrop_fog_f", COLO_FOG_F, 1}, {"fountain_f", FOUNTAIN_F, 1}, {"wwb_refract_f", WWB_REFRACT_F, 1},
    {"fx_bs16_puck_f", FX_BS16_PUCK_F, 1}, {"beam_box_v", BEAM_BOX_V, 0}, {"beam_trail_v", BEAM_TRAIL_V, 0},
    {"beam_square_v", BEAM_SQUARE_V, 0}, {"beam_box_f", BEAM_BOX_F, 1}, {"beam_square_f", BEAM_SQUARE_F, 1},
    {"fx_trinity_xel_instance_v", FX_TRINITY_XEL_INSTANCE_V, 0}, {"trinity_skin_v", TRINITY_SKIN_V, 0},
    {"char_solid_f", CHAR_SOLID_F, 1}, {"colo_wall_f", COLO_WALL_F, 1}, {"lit_glow1_f", LIT_GLOW1_F, 1},
    {"lit_glow2_f", LIT_GLOW2_F, 1}, {"lit_glow1_fog_f", LIT_GLOW1_FOG_F, 1},
    {"lit_glow2_fog_f", LIT_GLOW2_FOG_F, 1}, {"fx_mesh_instance_v", FX_MESH_INSTANCE_V, 0},
    {"trinity_petal_f", PETAL_F, 1}, {"challenge_box_f", CHALLENGE_BOX_F, 1},
    {"fx_ray_space_f", FX_RAY_SPACE_F, 1}, {"fx_ray_space_v", FX_RAY_SPACE_V, 0},
    {"fx_ray_beam_f", FX_RAY_BEAM_F, 1},
#define TRINITY_FAST_ENTRY(name, statements) {#name "_f", name##_source, 1},
    TRINITY_FAST_LIST(TRINITY_FAST_ENTRY)
#undef TRINITY_FAST_ENTRY
};

int lit_shaders_load(LitShaders *s) {
    const SceGxmProgram **slots[SHADER_COUNT] = {&s->vertex, &s->fragment, &s->fragment_masked, &s->tint_masked,
                                                 &s->particle_vertex, &s->particle_fragment, &s->sun_vertex,
                                                 &s->sun_fragment, &s->sun_fragment_masked, &s->roof_vertex,
                                                 &s->roof_fragment, &s->flame_vertex, &s->flame_fragment,
                                                 &s->smoke_fragment, &s->sky_fragment, &s->led_fragment,
                                                 &s->holo_fragment, &s->spot_vertex, &s->spot_fragment,
                                                 &s->sky_vertex, &s->smoke_vertex, &s->char_fragment,
                                                 &s->ray_cloak_fragment,
                                                 &s->monitor_vertex, &s->monitor_news, &s->monitor_plain,
                                                 &s->explosion_fragment, &s->sun_emissive, &s->lit_emissive,
                                                 &s->beam_fragment, &s->lab_fragment, &s->spot2_fragment, &s->belt_vertex,
                                                 &s->char_glass, &s->sky01_vertex, &s->sky01_fragment, &s->fog_fragment,
                                                 &s->dyn4_fragment, &s->energy_fragment, &s->pipe_glow_fragment,
                                                 &s->dyn1_fragment, &s->fire_fragment, &s->char_skin_vertex,
                                                 &s->lit_fog, &s->lit_fog_masked, &s->lit_fog_emissive, &s->fog_vertex,
                                                 &s->grade_fragment, &s->bloom_extract, &s->bloom_blur, &s->bloom_combine,
                                                 &s->xell_fragment, &s->xell_vertex, &s->spot2_vertex,
                                                 &s->electric_vertex, &s->electric_fragment,
                                                 &s->pyro_vertex, &s->pyro_fragment, &s->electric_glow,
                                                 &s->bloom_plain, &s->bloom_extract4, &s->lit_dyn4,
                                                 &s->lit_dyn4_masked, &s->lit_dyn1, &s->lit_dyn1_masked,
                                                 &s->sun_spot_vertex, &s->sun_dyn4, &s->sun_dyn4_masked, &s->sun_dyn1,
                                                 &s->sun_dyn1_masked, &s->hud_aurora, &s->dyn4_opaque, &s->dyn1_opaque,
                                                 &s->dyn2_opaque, &s->dyn2_masked,
                                                 &s->prison_vertex, &s->prison_fragment, &s->prison_masked,
                                                 &s->bloom_prison, &s->ray_water_vertex, &s->ray_water_fragment,
                                                 &s->ray_wave_fragment, &s->ray_monitor_fragment, &s->ray_helmet_fragment,
                                                 &s->ray_ice_fragment, &s->ray_cloak_flash_fragment, &s->updraft_fragment,
                                                 &s->colo_grade_fragment, &s->trinity_fragment, &s->trinity_xel_fragment,
                                                 &s->colo_fog_fragment, &s->fountain_fragment, &s->wwb_refract_fragment,
                                                 &s->bs16_puck_fragment, &s->beam_box_vertex, &s->beam_trail_vertex,
                                                 &s->beam_square_vertex, &s->beam_box_fragment,
                                                 &s->beam_square_fragment, &s->trinity_xel_instance_vertex,
                                                 &s->trinity_skin_vertex, &s->char_solid, &s->colo_wall,
                                                 &s->lit_glow[0][0], &s->lit_glow[0][1], &s->lit_glow[1][0],
                                                 &s->lit_glow[1][1], &s->fx_mesh_vertex, &s->petal_fragment,
                                                 &s->challenge_box_fragment, &s->ray_space_fragment, &s->ray_space_vertex,
                                                 &s->ray_beam_fragment};
    for (int i = 0; i < TRINITY_FAST_PROGRAMS; i++) slots[TRINITY_FAST_SHADER + i] = &s->trinity_fast[i];
    for (int i = 0; i < SHADER_COUNT; i++) *slots[i] = &SHADERS[i];
    snprintf(s->status, sizeof(s->status), "1-pass (GLSL)");
    return 0;
}
