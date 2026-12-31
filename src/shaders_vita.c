#include "shaders_vita.h"
#include "hud_aurora_shader.h"

#include <psp2/io/stat.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/shacccg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CACHE_DIR "ux0:data/mn9vita/shaders"
#define BUNDLE_DIR "app0:data/shaders"  /* vita-ui/shaders, compiled on a Vita */

static const char LIT_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, uniform float4x4 wvp,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vLightcoord : TEXCOORD1)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "}\n";

static const char BELT_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, uniform float4x4 wvp, uniform float4 uUv,\n"
    "          uniform float2 uUvOffset, float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0,\n"
    "          float2 out vLightcoord : TEXCOORD1)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = float2(dot(aTexcoord, uUv.xy), dot(aTexcoord, uUv.zw)) + uUvOffset;\n"
    "    vLightcoord = aLightcoord;\n"
    "}\n";

/* Alpha = bloom emission mask (BLOOM_EXTRACT_F): lit surfaces 0, emitters their emission share. Level shaders take it
   from uTint.a (main.c batch_emitter: 1 for unlit batches). */
#define EMISSION_SHARE(E, O) "saturate(max(" E ".r, max(" E ".g, " E ".b)) / max(max(" O ".r, max(" O ".g, " O ".b)), 0.004h))"

static const char LIT_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1, uniform half4 uTint)\n"
    "{\n"
    "    return half4(tex2D(diffuse, vTexcoord).rgb * tex2D(lightmap, vLightcoord).rgb * uTint.rgb, uTint.a);\n"
    "}\n";

static const char LIT_MASKED_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1, uniform half4 uTint)\n"
    "{\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    "    if (c.a < 0.5h) discard;\n"
    "    return half4(c.rgb * tex2D(lightmap, vLightcoord).rgb * uTint.rgb, uTint.a);\n"
    "}\n";

/* Pairs with vita2d's texture_v (position + one texcoord). */
static const char TINT_MASKED_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D diffuse : TEXUNIT0, uniform half4 uTint)\n"
    "{\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    "    if (c.a < 0.5h) discard;\n"
    "    return c * uTint;\n"
    "}\n";

static const char PARTICLE_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aColor, uniform float4x4 wvp,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float4 out vColor : TEXCOORD1)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vColor = aColor;\n"
    "}\n";

/* Premultiplied texture and vertex colour; rgb scaled back up from the 0..4 vertex colour range. */
static const char PARTICLE_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, half4 vColor : TEXCOORD1, uniform sampler2D tex : TEXUNIT0)\n"
    "{\n"
    "    half4 c = tex2D(tex, vTexcoord);\n"
    "    return half4(c.rgb * vColor.rgb * 4.0h, c.a * vColor.a);\n"
    "}\n";

/* PARTICLE_F for fire sprites: colour clamped before the uCoverage opacity (bright HDR fireballs stay solid else). */
static const char FX_FIRE_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, half4 vColor : TEXCOORD1, uniform sampler2D tex : TEXUNIT0,\n"
    "           uniform half4 uCoverage)\n"
    "{\n"
    "    half4 c = tex2D(tex, vTexcoord);\n"
    "    return half4(saturate(c.rgb * vColor.rgb * 4.0h), c.a * vColor.a) * uCoverage.x;\n"
    "}\n";

/* Colour math in half precision; texture coordinates stay float and come straight from varyings (prefetchable). */
#define SUN_SIGNATURE                                                                                            \
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float2 vShadow : TEXCOORD2,\n"      \
    "           half vNdl : TEXCOORD3, uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n" \
    "           uniform sampler2D shadow : TEXUNIT2, uniform half4 uTint, uniform half4 uSun, uniform half4 uDecode)\n"

/* As the desktop sun, with gamma 2.2 approximated by 2 (square / sqrt; exact where the sun adds nothing):
   display-space lightmap to linear, plus sun * N.L * engine SDF decode (uDecode.w = shadowed). The decode's
   exponent is 2 on every sun level (main.c load_sun checks it): a square, no pow per pixel. */
#define SUN_LIGHT                                                                                                \
    "    half s = saturate(((half)tex2D(shadow, vShadow).r + uDecode.x) * uDecode.y);\n"                          \
    "    s = lerp(1.0h, s * s, uDecode.w);\n"                                                                      \
    "    half3 m = (half3)tex2D(lightmap, vLightcoord).rgb * uTint.rgb;\n"                                         \
    "    half3 l = m * m + uSun.rgb * (vNdl * s);\n"

static const char SUN_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, float4 aSun, uniform float4x4 wvp,\n"
    "          uniform float4 uUv, uniform float2 uUvOffset,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vLightcoord : TEXCOORD1,\n"
    "          float2 out vShadow : TEXCOORD2, half out vNdl : TEXCOORD3)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = float2(dot(aTexcoord, uUv.xy), dot(aTexcoord, uUv.zw)) + uUvOffset;\n"
    "    vLightcoord = aLightcoord;\n"
    "    vShadow = aSun.xy;\n"
    "    vNdl = aSun.z;\n"
    "}\n";

static const char SUN_F[] =
    SUN_SIGNATURE
    "{\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    SUN_LIGHT
    "    return half4(c.rgb * sqrt(l), 0.0h);\n"
    "}\n";

static const char SUN_MASKED_F[] =
    SUN_SIGNATURE
    "{\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    "    if (c.a < 0.5h) discard;\n"
    SUN_LIGHT
    "    return half4(c.rgb * sqrt(l), 0.0h);\n"
    "}\n";

/* Base plus its additive emission copy (level batch_pair) in one pass: as a second pass it z-fought on hardware. */
static const char SUN_EMISSIVE_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float2 vShadow : TEXCOORD2,\n"
    "           half vNdl : TEXCOORD3, uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"
    "           uniform sampler2D shadow : TEXUNIT2, uniform sampler2D emissive : TEXUNIT3, uniform half4 uTint,\n"
    "           uniform half4 uSun, uniform half4 uDecode, uniform half4 uEmissive)\n"
    "{\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    SUN_LIGHT
    "    half3 e = (half3)tex2D(emissive, vTexcoord).rgb * uEmissive.rgb, o = c.rgb * sqrt(l) + e;\n"
    "    return half4(o, " EMISSION_SHARE("e", "o") ");\n"
    "}\n";

static const char LIT_EMISSIVE_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"
    "           uniform sampler2D emissive : TEXUNIT2, uniform half4 uTint, uniform half4 uEmissive)\n"
    "{\n"
    "    half3 e = (half3)tex2D(emissive, vTexcoord).rgb * uEmissive.rgb;\n"
    "    half3 o = tex2D(diffuse, vTexcoord).rgb * tex2D(lightmap, vLightcoord).rgb * uTint.rgb + e;\n"
    "    return half4(o, max(uTint.a, " EMISSION_SHARE("e", "o") "));\n"
    "}\n";

/* lit_f / lit_masked_f / lit_emissive_f under the stage's height fog (level MN9H, gamma 2 approximation):
   uFog.rgb = fog colour * amount, uFog.a = 1 - amount. */
static const char LIT_FOG_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1, uniform half4 uTint,\n"
    "           uniform half4 uFog)\n"
    "{\n"
    "    half3 c = tex2D(diffuse, vTexcoord).rgb * tex2D(lightmap, vLightcoord).rgb * uTint.rgb;\n"
    "    return half4(sqrt(c * c * uFog.a + uFog.rgb), uTint.a);\n"
    "}\n";

/* SPOT_V passes a perspective-correct camera-to-surface ray when uOrigin is the eye. */
static const char COLO_FOG_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float3 vWorld : TEXCOORD2,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"
    "           uniform sampler2D glow : TEXUNIT2, uniform half4 uGlow,\n"
    "           uniform half4 uTint, uniform half4 uFog, uniform float4 uRay)\n"
    "{\n"
    "    float distance = length(vWorld), h = uRay.y * vWorld.z;\n"
    "    float shape = abs(h) < 0.0001f ? 1.0f : (1.0f - exp2(-h)) / h;\n"
    "    float travel = distance < uRay.w ? 0.0f : max(distance - uRay.z, 0.0f);\n"
    "    half amount = (half)min(1.0f - exp2(-uRay.x * shape * travel), (float)uFog.a);\n"
    "    if (uTint.a < 0.0h) {\n"
    "        float3 reflection = tex2D(lightmap, vTexcoord).rgb * 2.0f - 1.0f;\n"
    "        float3 view = -vWorld / max(distance, 1e-10f);\n"
    "        float specular = pow(saturate(dot(reflection, view)), 15.0f);\n"
    "        float3 lin = pow(max(tex2D(diffuse, vTexcoord).rgb, 0.0f), 2.2f) + (float3)uTint.rgb * specular;\n"
    "        if (uFog.a > 0.0h) lin = lerp(lin, (float3)uFog.rgb, (float)amount);\n"
    "        return half4(pow(max(lin, 0.0f), 1.0f / 2.2f), 0.0h);\n"
    "    }\n"
    "    half3 c = tex2D(diffuse, vTexcoord).rgb * tex2D(lightmap, vLightcoord).rgb * uTint.rgb;\n"
    "    if (uGlow.a > 0.0h) {\n"
    "        half3 e = tex2D(glow, vTexcoord).rgb * uGlow.rgb;\n"
    "        float3 lit = pow((float3)c, 2.2f) + pow((float3)e, 2.2f);\n"
    "        half3 outColor = (half3)pow(lerp(lit, (float3)uFog.rgb, (float)amount), 1.0f / 2.2f);\n"
    "        return half4(outColor, " EMISSION_SHARE("e", "outColor") ");\n"
    "    }\n"
    "    return half4(sqrt(lerp(c * c, uFog.rgb, amount)), uTint.a);\n"
    "}\n";

/* The arena's glowing walls: COLO_FOG_F's uGlow case. pow 2.2 and pow 1/2.2 are polynomials around a square and one
   square root (within 0.6/255 of the powers over the walls' fog range), the fog's (1 - 2^-h) / h its series (h is
   under 0.25 on the walls), and the light is half precision. uFog.rgb is linear. */
static const char COLO_WALL_F[] =
    "half3 toLinear(half3 x) { return x * x * ((x * -0.2139h + 0.5808h) * x + 0.6192h); }\n"
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float3 vWorld : TEXCOORD2,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"
    "           uniform sampler2D glow : TEXUNIT2, uniform half4 uGlow,\n"
    "           uniform half4 uTint, uniform half4 uFog, uniform float4 uRay)\n"
    "{\n"
    "    half h = (half)(uRay.y * vWorld.z);\n"
    "    half shape = (h * 0.0555h - 0.2402h) * h + 0.6931h;\n"
    "    float travel = max(length(vWorld) - uRay.z, 0.0f) * uRay.x;\n"
    "    half amount = min(1.0h - (half)exp2(-travel * shape), uFog.a);\n"
    "    half3 c = (half3)tex2D(diffuse, vTexcoord).rgb * (half3)tex2D(lightmap, vLightcoord).rgb * uTint.rgb;\n"
    "    half3 e = (half3)tex2D(glow, vTexcoord).rgb * uGlow.rgb;\n"
    "    half3 s = sqrt(lerp(toLinear(c) + toLinear(e), uFog.rgb, amount));\n"
    "    half3 o = s * ((s * 0.0995h - 0.2621h) * s + 1.1603h) + 0.0086h;\n"
    "    return half4(o, " EMISSION_SHARE("e", "o") ");\n"
    "}\n";

/* lit_f / lit_fog_f plus one or two glow overlays (Level.glow_slot), added in display space after the fog as their own
   additive draws did; their alpha marked the pixels as emitters. */
#define LIT_GLOW_SIGNATURE(MORE)                                                                                     \
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"                                     \
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"                      \
    "           uniform sampler2D glow0 : TEXUNIT2, uniform half4 uTint, uniform half4 uGlow0" MORE ")\n{\n"         \
    "    half3 c = (half3)tex2D(diffuse, vTexcoord).rgb * (half3)tex2D(lightmap, vLightcoord).rgb * uTint.rgb;\n"    \
    "    half4 e = (half4)tex2D(glow0, vTexcoord) * uGlow0;\n"
#define LIT_GLOW_FOG_ARG ", uniform half4 uFog"
#define LIT_GLOW_TWO_ARG ",\n           uniform sampler2D glow1 : TEXUNIT3, uniform half4 uGlow1"
#define LIT_GLOW_TWO "    e += (half4)tex2D(glow1, vTexcoord) * uGlow1;\n"
#define LIT_GLOW_FOG "    c = sqrt(c * c * uFog.a + uFog.rgb);\n"
#define LIT_GLOW_OUT "    return half4(c + e.rgb, saturate(uTint.a + e.a));\n}\n"
static const char LIT_GLOW1_F[] = LIT_GLOW_SIGNATURE("") LIT_GLOW_OUT;
static const char LIT_GLOW2_F[] = LIT_GLOW_SIGNATURE(LIT_GLOW_TWO_ARG) LIT_GLOW_TWO LIT_GLOW_OUT;
static const char LIT_GLOW1_FOG_F[] = LIT_GLOW_SIGNATURE(LIT_GLOW_FOG_ARG) LIT_GLOW_FOG LIT_GLOW_OUT;
static const char LIT_GLOW2_FOG_F[] =
    LIT_GLOW_SIGNATURE(LIT_GLOW_FOG_ARG LIT_GLOW_TWO_ARG) LIT_GLOW_TWO LIT_GLOW_FOG LIT_GLOW_OUT;

static const char LIT_FOG_MASKED_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1, uniform half4 uTint,\n"
    "           uniform half4 uFog)\n"
    "{\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    "    if (c.a < 0.5h) discard;\n"
    "    c.rgb *= tex2D(lightmap, vLightcoord).rgb * uTint.rgb;\n"
    "    return half4(sqrt(c.rgb * c.rgb * uFog.a + uFog.rgb), uTint.a);\n"
    "}\n";

static const char LIT_FOG_EMISSIVE_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"
    "           uniform sampler2D emissive : TEXUNIT2, uniform half4 uTint, uniform half4 uEmissive, uniform half4 uFog)\n"
    "{\n"
    "    half3 e = (half3)tex2D(emissive, vTexcoord).rgb * uEmissive.rgb;\n"
    "    half3 o = tex2D(diffuse, vTexcoord).rgb * tex2D(lightmap, vLightcoord).rgb * uTint.rgb + e;\n"
    "    return half4(sqrt(o * o * uFog.a + uFog.rgb), max(uTint.a, " EMISSION_SHARE("e", "o") "));\n"
    "}\n";

/* Painted roof (M_Tut_Bill00_01), the desktop roof shader's default mode 5 with the sun on. */
static const char ROOF_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, float4 aSun, float3 aTangent, float3 aBitangent,\n"
    "          float3 aNormal, uniform float4x4 wvp, uniform float4 uCamera,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vLightcoord : TEXCOORD1,\n"
    "          float2 out vShadow : TEXCOORD2, float3 out vT : TEXCOORD3, float3 out vB : TEXCOORD4,\n"
    "          float3 out vN : TEXCOORD5, float3 out vEye : TEXCOORD6)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "    vShadow = aSun.xy;\n"
    "    vT = aTangent;\n"
    "    vB = aBitangent;\n"
    "    vN = aNormal;\n"
    "    float3 view = uCamera.xyz - aPosition;\n"
    "    vEye = float3(dot(view, aTangent), dot(view, aBitangent), dot(view, aNormal));\n"
    "}\n";

/* sRGB maps are decoded after filtering (the desktop decodes before); gamma 2.2 approximated by 2 like the sun. */
static const char ROOF_F[] =
    "float3 weights(float3 v)\n"
    "{\n"
    "    float3 w = saturate(float3(dot(v, float3(0.0f, 0.816497f, 0.577350f)), dot(v, float3(-0.707107f, -0.408248f, 0.577350f)),\n"
    "                               dot(v, float3(0.707107f, -0.408248f, 0.577350f))));\n"
    "    return w * w;\n"
    "}\n"
    "half3 srgb(half3 c) { return c * c; }\n"
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float2 vShadow : TEXCOORD2,\n"
    "           float3 vT : TEXCOORD3, float3 vB : TEXCOORD4, float3 vN : TEXCOORD5, float3 vEye : TEXCOORD6,\n"
    "           uniform sampler2D baseMap : TEXUNIT0, uniform sampler2D paintMap : TEXUNIT1,\n"
    "           uniform sampler2D normalMap : TEXUNIT2, uniform sampler2D reflectionMap : TEXUNIT3,\n"
    "           uniform sampler2D reflectMask : TEXUNIT4, uniform sampler2D averageMap : TEXUNIT5,\n"
    "           uniform sampler2D directionMap : TEXUNIT6, uniform sampler2D shadowMap : TEXUNIT7,\n"
    "           uniform float4 uAverage, uniform float4 uDirectional, uniform float4 uDecode, uniform float4 uSun)\n"
    "{\n"
    "    float3 n = normalize(vN);\n"
    "    float3 t = normalize(vT - n * dot(vT, n));\n"
    "    float3 c = cross(n, t);\n"
    "    float3 b = normalize(c) * (dot(c, vB) < 0.0f ? -1.0f : 1.0f);\n"
    "    float3 v = normalize(tex2D(normalMap, vTexcoord).rgb * 2.0f - 1.0f);\n"
    "    half3 average = srgb((half3)tex2D(averageMap, vLightcoord).rgb) * (half3)uAverage.rgb;\n"
    "    half3 directional = srgb((half3)tex2D(directionMap, vLightcoord).rgb) * (half3)uDirectional.rgb;\n"
    "    half3 light = average * dot(directional, (half3)weights(v));\n"
    "    float3 world = normalize(t * v.x + b * v.y + n * v.z);\n"
    "    half s = saturate(((half)tex2D(shadowMap, vShadow).r + (half)uDecode.x) * (half)uDecode.y);\n"
    "    s *= s;\n"
    "    light += (half3)uSun.rgb * (s * (half)max(dot(world, float3(-0.82091216f, 0.25677663f, 0.51006763f)), 0.0f));\n"
    "    half3 base = lerp(srgb((half3)tex2D(baseMap, vTexcoord).rgb), half3(0.2h, 0.04h, 0.0h),\n"
    "                      srgb((half3)tex2D(paintMap, vTexcoord).rgb));\n"
    "    float3 e = normalize(vEye);\n"
    "    float3 r = 2.0f * dot(v, e) * v - e;\n"
    "    base = lerp(base, srgb((half3)tex2D(reflectionMap, r.xy).rgb), srgb((half3)tex2D(reflectMask, vTexcoord).rgb) * 0.25h);\n"
    "    half3 result = base * light + 0.1h * average * dot(directional, (half3)weights(r));\n"
    "    return half4(sqrt(max(result, 0.0h)), 0.0h);\n"
    "}\n";

/* Ported particle materials (particles.h FX_MAT_*), as the desktop: sRGB decoded, linear, gamma-corrected.
   Vertex colours are 0..4 (FX_COLOR_RANGE) and not premultiplied. */
static const char FX_FLAME_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aColor, float4 aColor2, uniform float4x4 wvp,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float4 out vColor : TEXCOORD1,\n"
    "          float4 out vColor2 : TEXCOORD2)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vColor = aColor;\n"
    "    vColor2 = aColor2;\n"
    "}\n";

/* Gm31_flame_m: eroded where tex.r^2.2 (in alpha, effects_load) * alpha < 1/3 (soft edge); rgb = (tex + colour) *
   dynamic parameter; premultiplied with uCoverage (Graphics menu flame opacity) so the background shows through (the
   original draws it opaque). */
static const char FX_FLAME_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, half4 vColor : TEXCOORD1, half4 vColor2 : TEXCOORD2,\n"
    "           uniform sampler2D tex : TEXUNIT0, uniform half4 uCoverage)\n"
    "{\n"
    "    half4 x = (half4)tex2D(tex, vTexcoord);\n"
    "    half a = (x.a * vColor.a - 0.3333h) * uCoverage.y;\n"
    "    if (a <= 0.0h) discard;\n"
    "    a = min(a, 1.0h);\n"
    "    return half4(sqrt((x.rgb * x.rgb * vColor.rgb + vColor2.rgb) * 4.0h) * a, a * uCoverage.x);\n"
    "}\n";

/* eff_Explosion3_m: cut out where erode.r <= dynamic parameter 1 (vColor2.r) or fire(uv * 2).r * alpha <= 1/3, with
   gamma 2 instead of 2.2 (squares, no pow); rgb = fire * colour (vColor = sqrt(colour) / 2, fx_build), faded to
   uCoverage opacity (Graphics menu flame opacity; the original is opaque). */
static const char FX_BEAM_F[] =
    "half4 main(float2 uv : TEXCOORD0, half4 color : TEXCOORD1, half4 unused : TEXCOORD2,\n"
    "           uniform sampler2D pattern : TEXUNIT0, uniform sampler2D mask : TEXUNIT1, uniform float4 uBeam)\n"
    "{\n"
    "    if (uBeam.y > 8.5f) {\n"
    "        clip(4.0f * tex2D(pattern, uv).r * color.a - 1.0f / 3.0f);\n"
    "        return half4(pow(max(color.rgb * 4.0h, 0.0h), 1.0f / 2.2f), 1.0h);\n"
    "    }\n"
    "    if (uBeam.y > 7.5f) {\n"
    "        float2 centered = uv - 0.5f;\n"
    "        float2 rotated = float2(dot(float2(0.995004f, -0.099833f), centered),\n"
    "                                dot(float2(0.099833f, 0.995004f), centered)) + 0.5f;\n"
    "        float shape = pow(max(tex2D(pattern, uv).r, 0.0f), 2.2f);\n"
    "        float detail = pow(max(tex2D(mask, uv * 3.0f).r * tex2D(mask, uv).r, 0.0f), 2.2f);\n"
    "        float shifted = pow(max(tex2D(pattern, rotated).r, 0.0f), 2.2f);\n"
    "        float light = shape * color.a >= detail ? ceil((shifted + detail) * shape * 150.0f) / 60.0f : 0.0f;\n"
    "        return half4(pow(max(color.rgb * 1.6f * light, 0.0f), 1.0f / 2.2f) * uBeam.x, 0.0h);\n"
    "    }\n"
    "    if (uBeam.y > 6.5f) {\n"
    "        half4 t = (half4)tex2D(pattern, uv);\n"
    "        half a = saturate((t.r * color.a - 0.1h) * 30.0h);\n"
    "        if (a <= 0.0h) discard;\n"
    "        return half4(sqrt(saturate(color.rgb * 8.0h * t.g)) * a, a);\n"
    "    }\n"
    "    if (uBeam.y > 5.5f) {\n"
    "        half m = pow(max((half)tex2D(pattern, uv).r, 0.0001h), 2.2h) * color.a;\n"
    "        return half4(color.rgb * 4.0h * (m < 0.3333h ? m * 1.2h : 1.0h) + saturate(m * 3.0h - 1.0h) * 0.35h, 1.0h);\n"
    "    }\n"
    "    if (uBeam.y > 3.5f) {\n"
    "        bool burst = uBeam.y > 4.5f;\n"
    "        float2 first = burst ? uv * float2(0.4f, 1.0f) + uBeam.x * float2(0.1f, 0.0f) : uv + uBeam.x * float2(-0.3f, 0.1f);\n"
    "        float2 second = uv + uBeam.x * (burst ? float2(0.0f, 0.1f) : float2(0.1f, -0.2f));\n"
    "        half patternAlpha = (half)tex2D(pattern, first).r * (half)tex2D(pattern, second).r;\n"
    "        half alpha = saturate((burst ? patternAlpha + 0.2h : patternAlpha * 0.1h) * color.a);\n"
    "        return half4(color.rgb * 4.0h * alpha, alpha);\n"
    "    }\n"
    "    if (uBeam.y > 2.5f) {\n"
    "        half4 first = pow(max((half4)tex2D(pattern, uv * 24.0f + uBeam.x * float2(0.5f, 0.5f)), 0.0001h), 2.2h);\n"
    "        half4 second = pow(max((half4)tex2D(pattern, uv * 18.0f + uBeam.x * float2(0.1f, 0.5f)), 0.0001h), 2.2h);\n"
    "        half alpha = second.b * pow(max((half)tex2D(pattern, uv * float2(8, 10) + uBeam.x * float2(0.3f, 1)).r, 0.0001h), 2.2h) * color.a;\n"
    "        return half4(sqrt(max(color.rgb * 4.0h * first.g * second.g * alpha, 0.0h)), 0);\n"
    "    }\n"
    "    float2 at = float2(uv.x, uv.y * uBeam.y + uBeam.x);\n"
    "    if (uBeam.y < 1.5f) {\n"
    "        half light = pow(max((half)tex2D(pattern, at).r, 0.0h), 2.2h) * color.a;\n"
    "        return half4(pow(max(color.rgb * color.rgb * 32.0h * light, 0.0h), 1.0h / 2.2h), 0);\n"
    "    }\n"
    "    half opacity = (half)tex2D(pattern, at).r * (half)tex2D(mask, uv).r;\n"
    "    half alpha = saturate(pow(max(opacity, 0.0001h), 2.2h) * color.a);\n"
    "    return half4(sqrt(max(color.rgb * 4.0h, 0.0h)) * alpha, alpha);\n"
    "}\n";

/* bs20_ShockWave_m base pass; matches FX_RAY_WAVE_F in shaders_gl.c. */
static const char FX_RAY_WAVE_F[] =
    "float2 turn(float2 p) {\n"
    "    p -= 0.5f;\n"
    "    return float2(0.000796f * p.x - p.y, p.x + 0.000796f * p.y) + 0.5f;\n"
    "}\n"
    "half4 main(float2 uv : TEXCOORD0, half4 color : TEXCOORD1, half4 view : TEXCOORD2,\n"
    "           uniform sampler2D lampMask : TEXUNIT0, uniform sampler2D electricity : TEXUNIT1,\n"
    "           uniform float4 uWave)\n"
    "{\n"
    "    float lamp = tex2D(lampMask, uv * float2(1.0f, 0.7f) + float2(0.2f, 0.1f)).r;\n"
    "    float field = lamp * (tex2D(electricity, turn(float2(2.0f * uv.x, uv.y + 0.5f * uWave.x))).r\n"
    "                        + tex2D(electricity, turn(float2(3.0f * uv.x, uv.y + uWave.x))).r);\n"
    "    float a = saturate(field + 0.4f * lamp * color.a);\n"
    "    float3 eye = view.rgb * 2.0f - 1.0f;\n"
    "    float facing = max(0.0f, eye.z * rsqrt(max(dot(eye, eye), 0.00001f)));\n"
    "    float3 particle = color.rgb * 8.0f;\n"
    "    float3 dynamicColor = float3(1.0f, view.a, 0.0f);\n"
    "    float3 rgb = field < 0.5f ? particle : lerp(particle, dynamicColor, field > 0.5f ? facing : 1.0f);\n"
    "    return half4(pow(rgb, 1.0f / 2.2f) * a, a);\n"
    "}\n";

/* bs13_piece_m: reproduce pack_tangent_eye's U8N varyings before interpolation. */
static const char FX_TRINITY_XEL_INSTANCE_V[] =
    "void main(float3 aPosition, float4 aTangent, float4 aNormal, float4 aRow0, float4 aRow1, float4 aRow2,\n"
    "          float4 aEye, float2 aRim, float4 aColor, float4 aColor2, uniform float4x4 wvp,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float4 out vColor : TEXCOORD1,\n"
    "          float4 out vColor2 : TEXCOORD2)\n"
    "{\n"
    "    float4 p = float4(aPosition, 1.0f);\n"
    "    float3 world = float3(dot(aRow0, p), dot(aRow1, p), dot(aRow2, p));\n"
    "    float3 eye = (aEye.xyz - aPosition) * aEye.w;\n"
    "    float3 n = aNormal.xyz * 2.0f - 1.0f;\n"
    "    float3 t = aTangent.xyz * 2.0f - 1.0f;\n"
    "    float side = aNormal.w * 2.0f - 1.0f;\n"
    "    float3 b = side * cross(n, t);\n"
    "    t = side * cross(b, n);\n"
    "    float3 encoded = saturate(0.5f + 0.5f * float3(dot(eye, t), dot(eye, b), dot(eye, n)));\n"
    "    vColor2 = float4(floor(encoded * 255.0f + 0.5f) / 255.0f, aColor2.a);\n"
    "    vTexcoord = aRim;\n"
    "    vColor = aColor;\n"
    "    vPosition = mul(float4(world, 1.0f), wvp);\n"
    "}\n";

/* bs13_piece_m: matches FX_TRINITY_XEL_F in shaders_gl.c. */
static const char FX_TRINITY_XEL_F[] =
    "float4 main(float2 vTexcoord : TEXCOORD0, float4 vColor : TEXCOORD1, float4 vColor2 : TEXCOORD2)\n"
    "{\n"
    "    float3 eye = vColor2.rgb * 2.0 - 1.0;\n"
    "    float edge = 1.0 - max(0.0, eye.z * rsqrt(max(dot(eye, eye), 0.000001)));\n"
    "    edge *= edge; edge *= edge;\n"
    "    if (lerp(vColor.a, 1.0, edge) < 0.3333) discard;\n"
    "    float3 rgb = lerp(vColor.rgb * 4.0, float3(vTexcoord, vColor2.a), edge);\n"
    "    return float4(sqrt(max(rgb, 0.0)), 1.0);\n"
    "}\n";

/* Convergence Radiation, instanced; match the BEAM_* shaders in shaders_gl.c. aRow0..2: the particle's mesh-to-world
   matrix. */
static const char BEAM_BOX_V[] =
    "void main(float3 aPosition, float4 aTangent, float4 aNormal, float4 aRow0, float4 aRow1, float4 aRow2,\n"
    "          float4 aColor, float4 aColor2, uniform float4x4 wvp, uniform float4 uBeamEye,\n"
    "          float4 out vPosition : POSITION, float3 out vEye : TEXCOORD0, float3 out vBase : TEXCOORD1,\n"
    "          float3 out vRim : TEXCOORD2)\n"
    "{\n"
    "    float4 p = float4(aPosition, 1.0f);\n"
    "    float3 world = float3(dot(aRow0, p), dot(aRow1, p), dot(aRow2, p));\n"
    "    float3 to = (uBeamEye.xyz - world) * 0.001f;\n"
    "    float3 eye = aRow0.xyz * to.x + aRow1.xyz * to.y + aRow2.xyz * to.z;\n"
    "    float3 n = aNormal.xyz * 2.0f - 1.0f;\n"
    "    float3 t = aTangent.xyz * 2.0f - 1.0f;\n"
    "    float side = aNormal.w * 2.0f - 1.0f;\n"
    "    float3 b = cross(n, t) * side;\n"
    "    t = cross(b, n) * side;\n"
    "    vEye = float3(dot(eye, t), dot(eye, b), dot(eye, n));\n"
    "    vBase = aColor.rgb * 4.0f;\n"
    "    vRim = aColor2.rgb * 8.0f;\n"
    "    vPosition = mul(float4(world, 1.0f), wvp);\n"
    "}\n";
static const char BEAM_BOX_F[] =
    "half4 main(float3 vEye : TEXCOORD0, float3 vBase : TEXCOORD1, float3 vRim : TEXCOORD2)\n"
    "{\n"
    "    float edge = 1.0f - max(0.0f, vEye.z * rsqrt(max(dot(vEye, vEye), 0.000001f)));\n"
    "    edge *= edge; edge *= edge;\n"
    "    if (edge > 0.6667f) discard;\n"
    "    return half4((half3)sqrt(lerp(vBase, vRim, edge)), 1.0h);\n"
    "}\n";
/* aEye: the UV scale and offset, named as in shaders_gl.c. */
static const char FX_MESH_INSTANCE_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aRow0, float4 aRow1, float4 aRow2, float4 aEye, float4 aColor,\n"
    "          uniform float4x4 wvp,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float4 out vColor : TEXCOORD1)\n"
    "{\n"
    "    float4 p = float4(aPosition, 1.0f);\n"
    "    float3 world = float3(dot(aRow0, p), dot(aRow1, p), dot(aRow2, p));\n"
    "    vPosition = mul(float4(world, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord * aEye.xy + aEye.zw;\n"
    "    vColor = aColor;\n"
    "}\n";
static const char BEAM_TRAIL_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aRow0, float4 aRow1, float4 aRow2, float4 aColor,\n"
    "          uniform float4x4 wvp,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float4 out vColor : TEXCOORD1)\n"
    "{\n"
    "    float4 p = float4(aPosition, 1.0f);\n"
    "    float3 world = float3(dot(aRow0, p), dot(aRow1, p), dot(aRow2, p));\n"
    "    vPosition = mul(float4(world, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vColor = aColor;\n"
    "}\n";
static const char BEAM_SQUARE_V[] =
    "void main(float4 aPosition, float4 aCorner, float2 aTurn, float4 aRow0, float4 aRow1, float4 aRow2,\n"
    "          float4 aColor, float4 aColor2, uniform float4x4 wvp, uniform float4 uBeamRight, uniform float4 uBeamUp,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float4 out vColor : TEXCOORD1)\n"
    "{\n"
    "    float2 c = (aCorner.xy * 2.0f - 1.0f) * (aPosition.w * uBeamRight.w);\n"
    "    float2 turned = float2(c.x * aTurn.x - c.y * aTurn.y, c.x * aTurn.y + c.y * aTurn.x);\n"
    "    float4 p = float4(aPosition.xyz, 1.0f);\n"
    "    float3 world = float3(dot(aRow0, p), dot(aRow1, p), dot(aRow2, p));\n"
    "    world += uBeamRight.xyz * turned.x + uBeamUp.xyz * turned.y;\n"
    "    vPosition = mul(float4(world, 1.0f), wvp);\n"
    "    vTexcoord = aCorner.xy;\n"
    "    vColor = lerp(aColor, aColor2, aCorner.z);\n"
    "}\n";
static const char BEAM_SQUARE_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, half4 vColor : TEXCOORD1)\n"
    "{\n"
    "    return half4(vColor.rgb, 1.0h);\n"
    "}\n";

/* bs02_ice_m / bs02_ice02_m base pass; matches FX_RAY_ICE_F in shaders_gl.c. */
static const char FX_RAY_ICE_F[] =
    "half4 main(float2 uv : TEXCOORD0, half4 color : TEXCOORD1, half4 view : TEXCOORD2,\n"
    "           uniform sampler2D iceTex : TEXUNIT0)\n"
    "{\n"
    "    float4 ice = tex2D(iceTex, uv);\n"
    "    float3 base = pow(saturate(ice.rgb / max(ice.a, 0.0001f)), 2.2f);\n"
    "    float3 eye = view.rgb * 2.0f - 1.0f;\n"
    "    float facing = saturate(eye.z * rsqrt(max(dot(eye, eye), 0.00001f)));\n"
    "    if (view.a > 0.5f) {\n"
    "        float edge = 1.0f - facing;\n"
    "        edge *= edge; edge *= edge;\n"
    "        float3 particle = color.rgb * 4.0f / max(color.a, 0.0001f);\n"
    "        float3 tint = lerp(particle, float3(0.2f, 0.6f, 2.0f), edge);\n"
    "        return half4(ice.rgb * pow(tint, 1.0f / 2.2f) * (1.4f * color.a), 0.0f);\n"
    "    }\n"
    "    float3 rgb = lerp(base, float3(0.3f, 0.8f, 1.0f), pow(1.0f - facing, 0.9f));\n"
    "    return half4(pow(rgb, 1.0f / 2.2f) * ice.a * (color.rgb * 4.0f), ice.a * color.a);\n"
    "}\n";

/* Bs10_Gimmick / Base: match FX_BS16_PUCK_F in shaders_gl.c. */
static const char FX_BS16_PUCK_F[] =
    "half4 main(float2 uv : TEXCOORD0, half4 view : TEXCOORD2,\n"
    "           uniform sampler2D baseTex : TEXUNIT0, uniform sampler2D normalTex : TEXUNIT1) {\n"
    "    float4 base = tex2D(baseTex, uv);\n"
    "    if (base.a < 0.3333f) discard;\n"
    "    float3 n = saturate(tex2D(normalTex, uv).rgb * 2.0f - 1.0f);\n"
    "    float nz = n.z * rsqrt(max(dot(n, n), 0.00001f));\n"
    "    float shadow = lerp(0.55f, 1.0f, nz);\n"
    "    float3 eye = view.rgb * 2.0f - 1.0f;\n"
    "    float edge = 1.0f - saturate(eye.z * rsqrt(max(dot(eye, eye), 0.00001f)));\n"
    "    edge *= edge;\n"
    "    float3 rgb = pow(saturate(base.rgb / base.a), 2.2f) * (0.125f * shadow);\n"
    "    rgb += float3(0.502f, 0.753f, 1.0f) * (0.035f * edge * edge);\n"
    "    return half4(pow(rgb, 1.0f / 2.2f), 1.0f);\n"
    "}\n";

/* Match FX_RAY_CLOAK_FLASH_F in shaders_gl.c. */
static const char FX_RAY_CLOAK_FLASH_F[] =
    "half4 main(float2 uv : TEXCOORD0, half4 color : TEXCOORD1, uniform sampler2D maskTex : TEXUNIT0,\n"
    "           uniform float4 uCloakScroll) {\n"
    "    half mask = tex2D(maskTex, uv + uCloakScroll.xy).r * tex2D(maskTex, uv + uCloakScroll.zw).r;\n"
    "    return half4(color.rgb * 4.0h, color.a) * mask;\n"
    "}\n";

/* Match FX_UPDRAFT_F in shaders_gl.c. */
static const char FX_UPDRAFT_F[] =
    "half4 main(float2 uv : TEXCOORD0, half4 color : TEXCOORD1, uniform sampler2D lamp : TEXUNIT0,\n"
    "           uniform sampler2D water : TEXUNIT1, uniform float4 uUpdraft) {\n"
    "    float2 p = float2(uv.x - 1.0f, -1.0f);\n"
    "    const float c = -0.029200f, s = 0.999574f;\n"
    "    float2 a = float2(c*p.x + s*p.y, -s*p.x + c*p.y) + (s + 1.0f);\n"
    "    float2 b = float2(c*p.x - s*p.y, s*p.x + c*p.y) + (s + 1.0f);\n"
    "    float edge = min(0.7f, tex2D(lamp, a).r * tex2D(lamp, b).r * uUpdraft.z);\n"
    "    float2 st = uv * float2(1.0f, 3.0f);\n"
    "    float detail = tex2D(water, st + float2(0, frac(uUpdraft.w * 0.45f))).r\n"
    "                 * tex2D(water, st * uUpdraft.xy + float2(0, frac(uUpdraft.w * 0.25f))).r;\n"
    "    float emission = saturate(10.0f * edge * tex2D(lamp, uv + float2(0, 0.01f)).r * detail);\n"
    "    return half4(color.rgb * (4.0f * emission), 0.0f);\n"
    "}\n";

/* FX_BEAM_F mode 3 alone: (a*b*c*d)^2.2 equals the product of the four decoded samples, so one scalar pow. The
   scrolled coordinates are affine in the texcoord, so fx_xell_v computes them (no dependent reads). */
static const char FX_XELL_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aColor, uniform float4x4 wvp, uniform float4 uBeam,\n"
    "          float4 out vPosition : POSITION, float2 out vFirst : TEXCOORD0, float2 out vSecond : TEXCOORD1,\n"
    "          float2 out vThird : TEXCOORD2, half3 out vColor : TEXCOORD3)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vFirst = aTexcoord * 24.0f + uBeam.x * float2(0.5f, 0.5f);\n"
    "    vSecond = aTexcoord * 18.0f + uBeam.x * float2(0.1f, 0.5f);\n"
    "    vThird = aTexcoord * float2(8.0f, 10.0f) + uBeam.x * float2(0.3f, 1.0f);\n"
    "    vColor = (half3)(2.0f * sqrt(max(aColor.rgb * aColor.a, 0.0f)));\n"
    "}\n";

static const char FX_XELL_F[] =
    "half4 main(float2 vFirst : TEXCOORD0, float2 vSecond : TEXCOORD1, float2 vThird : TEXCOORD2,\n"
    "           half3 vColor : TEXCOORD3, uniform sampler2D pattern : TEXUNIT0)\n"
    "{\n"
    "    half first = (half)tex2D(pattern, vFirst).g;\n"
    "    half2 second = (half2)tex2D(pattern, vSecond).gb;\n"
    "    half third = (half)tex2D(pattern, vThird).r;\n"
    "    return half4(pow(max(first * second.x * second.y * third, 0.0001h), 1.1h) * vColor, 0.0h);\n"
    "}\n";

/* bs20_laser_m: core to rim by 1 - N.V, plus the rim colour times two scrolling samples; opaque. */
static const char FX_RAY_BEAM_F[] =
    "float4 main(float2 vTexcoord : TEXCOORD0, float4 vColor : TEXCOORD1, float4 vColor2 : TEXCOORD2,\n"
    "            uniform sampler2D pattern : TEXUNIT0, uniform float4 uBeam)\n"
    "{\n"
    "    float3 eye = vColor2.rgb * 2.0f - 1.0f;\n"
    "    float edge = 1.0f - max(0.0f, eye.z * rsqrt(max(dot(eye, eye), 0.000001f)));\n"
    "    float2 first = vTexcoord * float2(4.0f, 10.0f) + float2(0.0f, uBeam.x * 5.0f) - 0.5f;\n"
    "    float2 second = vTexcoord * float2(3.0f, 4.0f) + float2(0.0f, uBeam.x * 3.0f) - 0.5f;\n"
    "    float detail = tex2D(pattern, float2(-first.y, first.x) + 0.5f).r *\n"
    "                   tex2D(pattern, float2(-second.y, second.x) + 0.5f).r;\n"
    "    float3 rim = vColor.rgb * 4.0f;\n"
    "    float3 rgb = lerp(float3(1.0f, vColor.a, 0.0f), rim, edge) + pow(max(detail, 0.0001f), 2.2f) * rim;\n"
    "    return float4(pow(saturate(rgb), 1.0f / 2.2f), 1.0f);\n"
    "}\n";

/* pl03_BSend_m: fire.g * fire.r * gradation.r, decoded, times the particle colour; encoded like FX_XELL_F. */
static const char FX_RAY_SPACE_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aColor, uniform float4x4 wvp, uniform float4 uBeam,\n"
    "          float4 out vPosition : POSITION, float2 out vFirst : TEXCOORD0, float2 out vSecond : TEXCOORD1,\n"
    "          float2 out vThird : TEXCOORD2, half3 out vColor : TEXCOORD3)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vFirst = aTexcoord * float2(9.0f, 5.0f) + uBeam.x * float2(0.02f, -0.4f);\n"
    "    vSecond = aTexcoord * float2(10.0f, 8.0f) + uBeam.x * float2(-0.25f, 0.02f);\n"
    "    vThird = aTexcoord * float2(1.0f, 0.8f);\n"
    "    vColor = (half3)(2.0f * sqrt(max(aColor.rgb * aColor.a, 0.0f)));\n"
    "}\n";

static const char FX_RAY_SPACE_F[] =
    "half4 main(float2 vFirst : TEXCOORD0, float2 vSecond : TEXCOORD1, float2 vThird : TEXCOORD2,\n"
    "           half3 vColor : TEXCOORD3, uniform sampler2D pattern : TEXUNIT0, uniform sampler2D gradation : TEXUNIT1)\n"
    "{\n"
    "    half fire = (half)tex2D(pattern, vFirst).g * (half)tex2D(pattern, vSecond).r;\n"
    "    half shade = (half)tex2D(gradation, vThird).r;\n"
    "    return half4(pow(max(fire * shade, 0.0001h), 1.1h) * vColor, 0.0h);\n"
    "}\n";

/* FX_BEAM_F mode 1 (eff_electric_m) alone: source red-channel mask, scroll per vertex,
    gamma 2 approximation instead of 2.2. Screen-space bloom supplies the glow. */
static const char FX_ELECTRIC_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aColor, uniform float4x4 wvp, uniform float4 uBeam,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, half3 out vColor : TEXCOORD1)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = float2(aTexcoord.x, aTexcoord.y + uBeam.x);\n"
    "    vColor = (half3)(aColor.rgb * 5.656854249f);\n"
    "}\n";

static const char FX_ELECTRIC_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, half3 vColor : TEXCOORD1, uniform sampler2D pattern : TEXUNIT0)\n"
    "{\n"
    "    half s = (half)tex2D(pattern, vTexcoord).r;\n"
    "    return half4(s * vColor, 0.0h);\n"
    "}\n";

/* FX_ELECTRIC_F into the bloom target: radiance up to 8, stored as sqrt(radiance / 8). */
static const char FX_ELECTRIC_GLOW_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, half3 vColor : TEXCOORD1, uniform sampler2D pattern : TEXUNIT0)\n"
    "{\n"
    "    half s = (half)tex2D(pattern, vTexcoord).r;\n"
    "    return half4(s * vColor * 0.35355339h, 0.0h);\n"
    "}\n";

/* FX_BEAM_F mode 8 (bs01_flame_m, FX_MAT_PYRO_WALL) alone: the detail and rotated coordinates per vertex, half
   precision, and discard where the original adds black. */
static const char FX_PYRO_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aColor, uniform float4x4 wvp,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vDetail : TEXCOORD1,\n"
    "          float2 out vShifted : TEXCOORD2, half4 out vColor : TEXCOORD3)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vDetail = aTexcoord * 3.0f;\n"
    "    float2 c = aTexcoord - 0.5f;\n"
    "    vShifted = float2(dot(float2(0.995004f, -0.099833f), c), dot(float2(0.099833f, 0.995004f), c)) + 0.5f;\n"
    "    vColor = (half4)aColor;\n"
    "}\n";

static const char FX_PYRO_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vDetail : TEXCOORD1, float2 vShifted : TEXCOORD2,\n"
    "           half4 vColor : TEXCOORD3, uniform sampler2D pattern : TEXUNIT0, uniform sampler2D mask : TEXUNIT1,\n"
    "           uniform half4 uCoverage)\n"
    "{\n"
    "    half shape = pow(max((half)tex2D(pattern, vTexcoord).r, 0.0001h), 2.2h);\n"
    "    half detail = pow(max((half)tex2D(mask, vDetail).r * (half)tex2D(mask, vTexcoord).r, 0.0001h), 2.2h);\n"
    "    if (shape * vColor.a < detail) discard;\n"
    "    half shifted = pow(max((half)tex2D(pattern, vShifted).r, 0.0001h), 2.2h);\n"
    "    half light = ceil((shifted + detail) * shape * 150.0h) / 60.0h;\n"
    "    half3 o = pow(max(vColor.rgb * 1.6h * light, 0.0001h), 1.0h / 2.2h) * uCoverage.x;\n"
    "    return half4(o, max(o.r, max(o.g, o.b)));\n"
    "}\n";

static const char FX_EXPLOSION_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, half4 vColor : TEXCOORD1, half4 vColor2 : TEXCOORD2,\n"
    "           uniform sampler2D erode : TEXUNIT0, uniform sampler2D fire : TEXUNIT1, uniform half4 uCoverage)\n"
    "{\n"
    "    half3 x = (half3)tex2D(fire, vTexcoord * 2.0f).rgb;\n"
    "    half e = (half)tex2D(erode, vTexcoord).r;\n"
    "    if (e * e <= vColor2.r || x.r * x.r * vColor.a <= 0.3333h) discard;\n"
    "    return half4(saturate(x * vColor.rgb * 2.0h) * uCoverage.x, uCoverage.x);\n"
    "}\n";

/* eff_LongSmoke_m: the scrolled smoke/noise coordinates are affine in the texcoord, so the vertex shader computes them. */
static const char FX_SMOKE_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aColor, uniform float4x4 wvp, uniform float4 uScroll,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vA : TEXCOORD1,\n"
    "          float2 out vB : TEXCOORD2, half4 out vColor : TEXCOORD3)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vA = float2(aTexcoord.x + 1.0f, aTexcoord.y * 1.2f + 0.3f * uScroll.x);\n"
    "    vB = aTexcoord + uScroll.x * float2(0.1f, 0.4f);\n"
    "    vColor = half4((half3)(2.0f * sqrt(aColor.rgb)), (half)aColor.a);\n"
    "}\n";

/* Textures from effects_pack_smoke: x^1.1 (squared = decoded), smoke.g = the noise at vA; premultiplied output.
   vColor.rgb = 2 sqrt(colour), so smoke * vColor.rgb = sqrt(4 * decoded smoke * colour). */
static const char FX_SMOKE_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vA : TEXCOORD1, float2 vB : TEXCOORD2, half4 vColor : TEXCOORD3,\n"
    "           uniform sampler2D smoke : TEXUNIT0, uniform sampler2D noise : TEXUNIT1, uniform sampler2D edge : TEXUNIT2)\n"
    "{\n"
    "    half2 a = (half2)tex2D(smoke, vA).rg;\n"
    "    half b = (half)tex2D(noise, vB).r;\n"
    "    half e = (half)tex2D(edge, vTexcoord).r;\n"
    "    half alpha = min((a.y * a.y * 6.0h + b * b) * a.x * a.x * vColor.a * e * e, 1.0h);\n"
    "    return half4(a.x * vColor.rgb * alpha, alpha);\n"
    "}\n";

/* Sky stays at reverse-Z far depth, even where a stage extends beyond its authored dome. */
/* Cloud coordinates per vertex (affine in the texcoord). */
static const char SKY_V[] =
    "void main(float3 aPosition, float2 aTexcoord, uniform float4x4 wvp, uniform float4 uScroll,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vA : TEXCOORD1,\n"
    "          float2 out vB : TEXCOORD2, float2 out vC : TEXCOORD3)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vPosition.z = 0.0f;\n"
    "    vTexcoord = aTexcoord;\n"
    "    float2 w = aTexcoord * float2(2.0f, 1.0f);\n"
    "    vA = w + float2(uScroll.x, 0.0f);\n"
    "    vB = w + float2(uScroll.y, 0.0f);\n"
    "    vC = aTexcoord * float2(-3.0f, 1.0f) + float2(uScroll.z, 0.0f);\n"
    "}\n";

/* Gradient TEXUNIT0 (display-space), cloud masks TEXUNIT1. */
static const char SKY_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vA : TEXCOORD1, float2 vB : TEXCOORD2, float2 vC : TEXCOORD3,\n"
    "           uniform sampler2D gradient : TEXUNIT0, uniform sampler2D clouds : TEXUNIT1)\n"
    "{\n"
    "    half4 a = tex2D(clouds, vA), b = tex2D(clouds, vB), c = tex2D(clouds, vC);\n"
    "    half2 m = (b.bg * 0.5h + a.rg) * 0.5h;\n"
    "    half cloud = saturate(m.x * (1.0h + c.r)), haze = m.y * (1.0h + c.b);\n"
    "    half3 g = tex2D(gradient, vTexcoord).rgb;\n"
    "    half3 o = lerp(lerp(g * g, half3(1.0h, 1.0h, 1.0h), cloud), half3(0.2873h, 0.2873h, 0.2873h), haze);\n"
    "    return half4(sqrt(o), 0.0h);\n"
    "}\n";

/* M_MN_Sky01 (src/sky.h, BATCH_SKY_LUT): sky_v plus the view direction for the per-pixel sun. */
static const char SKY01_V[] =
    "void main(float3 aPosition, float2 aTexcoord, uniform float4x4 wvp, uniform float4 uScroll, uniform float4 uEye,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vA : TEXCOORD1,\n"
    "          float2 out vB : TEXCOORD2, float2 out vC : TEXCOORD3, float3 out vDir : TEXCOORD4)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vPosition.z = 0.0f;\n"
    "    vTexcoord = aTexcoord;\n"
    "    float2 w = aTexcoord * float2(2.0f, 1.0f);\n"
    "    vA = w + float2(uScroll.x, 0.0f);\n"
    "    vB = w + float2(uScroll.y, 0.0f);\n"
    "    vC = aTexcoord * float2(-3.0f, 1.0f) + float2(uScroll.z, 0.0f);\n"
    "    vDir = aPosition - uEye.xyz;\n"
    "}\n";

/* Colour table (display-space, 64 x 64) TEXUNIT0, L8 cloud masks TEXUNIT1; uSun = direction, 1 / radius; uCore /
   uGlow = the sun disc's core and edge colours. */
static const char SKY01_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vA : TEXCOORD1, float2 vB : TEXCOORD2, float2 vC : TEXCOORD3,\n"
    "           float3 vDir : TEXCOORD4, uniform sampler2D lut : TEXUNIT0, uniform sampler2D clouds : TEXUNIT1,\n"
    "           uniform float4 uSun, uniform half4 uCore, uniform half4 uGlow)\n"
    "{\n"
    "    float c1 = tex2D(clouds, vA).r, c2 = tex2D(clouds, vB).r, c3 = tex2D(clouds, vC).r;\n"
    "    float r = saturate((c2 * 0.5f + c1) * 0.5f * (1.0f + c3));\n"
    "    half3 sky = tex2D(lut, float2((0.5f + r * 63.0f) / 64.0f, vTexcoord.y)).rgb;\n"
    "    float t = length(normalize(vDir) - uSun.xyz) * uSun.w;\n"
    "    float core = 1.0f - smoothstep(0.35f, 0.45f, t), halo = saturate(1.0f - (t - 0.25f) / 0.75f);\n"
    "    halo = halo * halo * 0.95f;\n"
    "    float a = core + (1.0f - core) * halo;\n"
    "    half3 disc = lerp(uGlow.rgb, uCore.rgb, (half)(core / max(a, 0.0001f)));\n"
    "    return half4(lerp(sky, disc, (half)a), (half)a);\n"
    "}\n";

/* src/material_fx.h, as the desktop. Both pair with lit_v. LED board (additive): _E00, _E01, base on TEXUNIT0..2. */
static const char LED_F[] =
    "float3 lin(float4 c) { return pow(max(c.rgb, 0.0001f), 2.2f); }\n"
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D e0 : TEXUNIT0, uniform sampler2D e1 : TEXUNIT1,\n"
    "           uniform sampler2D base : TEXUNIT2, uniform float4 uScroll)\n"
    "{\n"
    "    float2 uv = vTexcoord;\n"
    "    float3 a = lin(tex2D(e0, uv + float2(uScroll.x, 0.0f))) * lin(tex2D(e0, float2(uv.x + uScroll.y, -uv.y))) *\n"
    "               lin(tex2D(e1, uv + float2(0.0f, uScroll.z))) * lin(tex2D(e1, uv + float2(0.0f, uScroll.w)));\n"
    "    float3 e = pow(max(float3(0.0f, 1.5f, 3.0f) * (1.0f - tex2D(base, uv).a) * a, 0.0001f), 1.0f / 2.2f);\n"
    "    return half4(e, max(e.r, max(e.g, e.b)));\n"
    "}\n";

/* Hologram poster (translucent): _00, _01 on TEXUNIT0..1; uHolo = cos, sin, opacity pulse. */
static const char LAB_F[] =
    "half4 main(float2 uv : TEXCOORD0, float2 maskUV : TEXCOORD1, uniform sampler2D image : TEXUNIT0,\n"
    "uniform sampler2D scan : TEXUNIT1, uniform sampler2D border : TEXUNIT2, uniform float4 uLab) {\n"
    "float2 wallUV=uLab.y>1.5f?maskUV:uv;\n"
    "float3 band=pow(max(tex2D(scan,wallUV+float2(0,uLab.x)).rgb,0.0001f),2.2f);\n"
    "float3 color; float alpha=1;\n"
    "if(uLab.y>0.5f&&uLab.y<1.5f){float4 edge=tex2D(border,maskUV);\n"
    "color=pow(max(tex2D(image,uv).rgb,0.0001f),2.2f)*saturate(band+0.6f)+pow(max(edge.rgb,0.0001f),2.2f);\n"
    "alpha=saturate(edge.a*10);}else{color=band*float3(0,1,0.6f)+\n"
    "pow(max(tex2D(border,wallUV*4).rgb,0.0001f),2.2f)+float3(0,0.1f,0.6f);\n"
    "if(uLab.y>1.5f){float4 panel=tex2D(image,uv);color=lerp(color,pow(max(panel.rgb,0.0001f),2.2f),saturate(panel.a*uLab.z));}}\n"
    "return half4(pow(max(color,0.0001f),1.0f/2.2f),alpha);}\n";

/* Gamma 2.2 approximated by 2 (square / sqrt), half colour math: the City's NBCA panels cost frames with 9 float pows. */
static const char HOLO_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D t0 : TEXUNIT0, uniform sampler2D t1 : TEXUNIT1,\n"
    "           uniform float4 uHolo)\n"
    "{\n"
    "    float2 d = vTexcoord - 0.5f;\n"
    "    float2 r = float2(uHolo.x * d.x - uHolo.y * d.y, uHolo.y * d.x + uHolo.x * d.y) + 0.5f;\n"
    "    half4 a = tex2D(t0, vTexcoord);\n"
    "    half3 b = tex2D(t1, r).rgb;\n"
    "    b *= b;\n"
    "    half3 e = a.rgb * a.rgb * 2.0h + b * half3(0.2h, 2.0h, 4.0h);\n"
    "    return half4(sqrt(e), saturate((b.r * 0.2h + a.a) * (half)uHolo.z));\n"
    "}\n";

/* Street light pass (src/street_lights.h), additive over the lit surface: position relative to uOrigin (the light),
   because the derivative normal of raw world coordinates (Y ~ 64000) speckles on the GPU. */
static const char SPOT_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, uniform float4x4 wvp, uniform float4 uOrigin,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vLightcoord : TEXCOORD1,\n"
    "          float3 out vWorld : TEXCOORD2)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "    vWorld = aPosition - uOrigin.xyz;\n"
    "}\n";

/* As the desktop: normal from screen derivatives facing the eye, spot light added to the lightmap in linear.
   uLight = pos, 1/R^2; uDir = direction, cos outer; uCone = 1/(cos inner - cos outer), falloff, masked. */
static const char SPOT_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float3 vWorld : TEXCOORD2,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"
    "           uniform float4 uLight, uniform float4 uDir, uniform float4 uColor, uniform float4 uCone,\n"
    "           uniform float4 uTint, uniform float4 uEye)\n"
    "{\n"
    "    float4 c = tex2D(diffuse, vTexcoord);\n"
    "    if (uCone.z > 0.5f && c.a < 0.5f) discard;\n"
    "    float3 L = uLight.xyz - vWorld;\n"
    "    float3 n = cross(ddx(vWorld), ddy(vWorld));\n"
    "    float f = dot(n, uEye.xyz - vWorld) < 0.0f ? -1.0f : 1.0f;\n"
    "    float d2 = dot(L, L);\n"
    "    float r = rsqrt(max(d2, 1e-12f));\n"
    "    float x = max(saturate(1.0f - d2 * uLight.w), 0.0001f);\n"
    "    float a = uCone.y == 2.0f ? x * x : pow(x, uCone.y);\n"
    "    float s = saturate((dot(L, -uDir.xyz) * r - uDir.w) * uCone.x);\n"
    "    float nl = saturate(dot(n, L) * f * r * rsqrt(max(dot(n, n), 1e-12f)));\n"
    "    half3 m = (half3)tex2D(lightmap, vLightcoord).rgb * (half3)uTint.rgb;\n"
    "    half3 add = (half3)uColor.rgb * (half)(a * s * s * nl);\n"
    "    return half4(c.rgb * (sqrt(m * m + add) - m), 0.0h);\n"
    "}\n";

/* Two point lights in one pass (point lights: cone factor 1); the sum equals two additive passes. N.L comes per vertex
   from spot2_vtx_v (face normals; the dot sign is per triangle, so facing is exact), attenuation stays per pixel.
   uLight/uLight2 = pos, 1/R^2; uFalloff = falloff, masked, falloff 2. */
static const char SPOT2_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, float3 aNormal, uniform float4x4 wvp,\n"
    "          uniform float4 uOrigin, uniform float4 uLight, uniform float4 uLight2, uniform float4 uEye,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vLightcoord : TEXCOORD1,\n"
    "          float3 out vWorld : TEXCOORD2, half2 out vNl : TEXCOORD3)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "    float3 p = aPosition - uOrigin.xyz;\n"
    "    vWorld = p;\n"
    "    float f = dot(aNormal, uEye.xyz - p) < 0.0f ? -1.0f : 1.0f;\n"
    "    float3 L = uLight.xyz - p, L2 = uLight2.xyz - p;\n"
    "    float2 d2 = float2(dot(L, L), dot(L2, L2));\n"
    "    vNl = (half2)saturate(float2(dot(aNormal, L), dot(aNormal, L2)) * f * rsqrt(max(d2, 1e-12f)));\n"
    "}\n";

static const char SPOT2_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float3 vWorld : TEXCOORD2,\n"
    "           half2 vNl : TEXCOORD3, uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"
    "           uniform float4 uLight, uniform float4 uLight2, uniform float4 uColor, uniform float4 uColor2,\n"
    "           uniform float4 uFalloff, uniform float4 uTint)\n"
    "{\n"
    "    float4 c = tex2D(diffuse, vTexcoord);\n"
    "    if (uFalloff.y > 0.5f && c.a < 0.5f) discard;\n"
    "    float3 L = uLight.xyz - vWorld, L2 = uLight2.xyz - vWorld;\n"
    "    float2 d2 = float2(dot(L, L), dot(L2, L2));\n"
    "    float2 x = max(saturate(1.0f - d2 * float2(uLight.w, uLight2.w)), 0.0001f);\n"
    "    float2 a = uFalloff.x == 2.0f && uFalloff.z == 2.0f ? x * x : pow(x, uFalloff.xz);\n"
    "    half3 m = (half3)tex2D(lightmap, vLightcoord).rgb * (half3)uTint.rgb;\n"
    "    half3 add = (half3)uColor.rgb * (half)(a.x * vNl.x);\n"
    "    half3 add2 = (half3)uColor2.rgb * (half)(a.y * vNl.y);\n"
    "    return half4(c.rgb * (sqrt(m * m + add) + sqrt(m * m + add2) - 2.0h * m), 0.0h);\n"
    "}\n";

/* RayEff1 / RayMant2 skinned base passes; match RAY_HELMET_F in shaders_gl.c. */
static const char RAY_HELMET_F[] =
    "float4 main(float2 uv : TEXCOORD0, uniform sampler2D noiseMap : TEXUNIT0,\n"
    "            uniform sampler2D muffMap : TEXUNIT1, uniform sampler2D gradeMap : TEXUNIT2,\n"
    "            uniform float3 uXelParams, uniform float4 uXelTint)\n"
    "{\n"
    "    float2 detailUV = uXelParams.y * uv;\n"
    "    bool cape = uXelParams.y == 1.0f;\n"
    "    float t = uXelParams.x;\n"
    "    float2 a = frac(t * float2(0.0f, 0.25f));\n"
    "    float2 b = frac(t * float2(-0.02f, 0.25f));\n"
    "    float2 c = frac(t * float2(0.02f, 0.35f));\n"
    "    float2 d = frac(t * float2(0.02f, 0.25f));\n"
    "    float2 e = frac(t * float2(-0.02f, 0.20f));\n"
    "    float4 muff = tex2D(muffMap, uv);\n"
    "    float4 flow = tex2D(noiseMap, uv + a);\n"
    "    float noise = tex2D(noiseMap, detailUV + b).b + tex2D(noiseMap, detailUV + c).r;\n"
    "    float field = (muff.b * (flow.g + muff.r)) * noise + muff.a;\n"
    "    float mask = muff.g + field;\n"
    "    if (max(mask, muff.r) * uXelTint.a < 0.2f) discard;\n"
    "    if (uXelParams.z > 0.5f) return float4(0, 0, 0, 0);\n"
    "    float blue = cape ? flow.b : tex2D(noiseMap, detailUV + a).b;\n"
    "    float detail = ((tex2D(noiseMap, detailUV + d).g + tex2D(noiseMap, detailUV + e).g) * field) * blue;\n"
    "    float gradeU = (abs(detail) >= 0.000001f ? detail * detail * muff.g : 0.0f) + (mask + 0.3f);\n"
    "    float3 grade = tex2D(gradeMap, float2(gradeU, cape ? 0.5f : 0.0f)).rgb;\n"
    "    float3 emission = grade * (cape ? 1.0f : 0.3f);\n"
    "    float3 lin = emission + grade * muff.b;\n"
    "    return float4(sqrt(lin) * uXelTint.rgb, " EMISSION_SHARE("emission", "lin") ");\n"
    "}\n";

/* BS13 base-pass mask/grade inputs; matches TRINITY_F in shaders_gl.c. */
static const char TRINITY_F[] =
    "float4 main(float2 uv : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "            uniform sampler2D t0 : TEXUNIT0, uniform sampler2D t1 : TEXUNIT1,\n"
    "            uniform sampler2D t2 : TEXUNIT2, uniform sampler2D t3 : TEXUNIT3,\n"
    "            uniform sampler2D t4 : TEXUNIT4, uniform sampler2D t5 : TEXUNIT5,\n"
    "            uniform sampler2D t6 : TEXUNIT6, uniform float4 uTrinity, uniform float4 uTrinityTint)\n"
    "{\n"
    "    float t = uTrinity.x;\n"
    "    if (uTrinity.y == 4.0f) {\n"
    "        float3 m = tex2D(t0, uv).rgb;\n"
    "        float n = tex2D(t1, uv + frac(t * float2(-0.01f, -0.10f))).r +\n"
    "                  tex2D(t2, uv + frac(t * float2(0.015f, -0.15f))).r;\n"
    "        float edge = 1.0f - saturate((vLightcoord.y - 0.015625f) / 0.96875f);\n"
    "        float f = pow(1.0f - edge * edge * edge, 10.0f);\n"
    "        if (uTrinity.z * (m.b + f * (m.g + n)) < 0.05f) discard;\n"
    "        if (uTrinity.w > 0.5f) return float4(0, 0, 0, 0);\n"
    "        float2 gradeUV = saturate(float2(f * (m.r * n + m.g) * m.r, m.r));\n"
    "        float3 detail4 = tex2D(t4, uv + frac(t * float2(-0.50f, -0.20f))).rgb;\n"
    "        float3 detail5 = tex2D(t5, uv + frac(t * float2(0.015f, -0.50f))).rgb;\n"
    "        float3 rgb = tex2D(t3, gradeUV).rgb + m.r * float3(1.0f, 0.05f, 0.1f) * detail4 * detail5;\n"
    "        return float4(sqrt(rgb) * uTrinityTint.rgb * uTrinityTint.w, 1.0f);\n"
    "    }\n"
    "    if (uTrinity.y >= 5.0f) {\n"
    "        float4 m = tex2D(t0, uv);\n"
    "        float nv = saturate((vLightcoord.y - 0.015625f) / 0.96875f);\n"
    "        float edge = 1.0f - nv; edge = edge * edge * edge; edge *= edge;\n"
    "        float n = tex2D(t3, uv + frac(t * float2(-0.02f, 0.20f))).r +\n"
    "                  tex2D(t1, uv + frac(t * float2(0.02f, 0.25f))).a;\n"
    "        float sub = tex2D(t1, uv + frac(t * float2(0.0f, 0.15f))).b;\n"
    "        float a = m.g + m.a + m.b * (m.r + sub) * n - edge;\n"
    "        float pan = tex2D(t1, uv + frac(t * float2(0.02f, 0.15f))).r +\n"
    "                    tex2D(t1, uv + frac(t * float2(-0.02f, 0.10f))).g;\n"
    "        float2 sm = tex2D(t5, uv).rg;\n"
    "        float3 ramp = tex2D(t6, float2(sm.r + sm.g * pan, 0.0f)).rgb;\n"
    "        if (max(1.5f * m.r, a - edge) * ramp.r * uTrinity.z < 0.2f) discard;\n"
    "        if (uTrinity.w > 0.5f) return float4(0, 0, 0, 0);\n"
    "        float3 grade = tex2D(t4, float2(a, nv)).rgb;\n"
    "        if (uTrinity.y == 6.0f) grade += pan * tex2D(t2, uv + frac(t * float2(0.0f, 0.25f))).rgb;\n"
    "        return float4(sqrt(lerp(ramp, grade, ramp.b)) * uTrinityTint.rgb * uTrinityTint.w, 1);\n"
    "    }\n"
    "    float2 p = uv + frac(t * float2(-0.02, 0.18)), q = uv + frac(t * float2(0.03, -0.22));\n"
    "    float2 s = uv + frac(t * float2(0.0, 0.26));\n"
    "    float4 m = tex2D(t0, uv);\n"
    "    float n = tex2D(t1, p).r + tex2D(t2, q).r, sub = tex2D(t3, s).r;\n"
    "    float field = m.a + m.b * (m.r + sub) * n;\n"
    "    float a = m.g + field, coverage = max(m.r, a);\n"
    "    float3 color;\n"
    "    if (uTrinity.y == 2.0) {\n"
    "        float edge = 1.0 - saturate((vLightcoord.y - 0.015625) / 0.96875);\n"
    "        edge = edge * edge * edge; edge *= edge;\n"
    "        coverage = max(1.5 * m.r, a - 2.0 * edge);\n"
    "        color = tex2D(t4, float2(a - edge, -edge)).rgb;\n"
    "    } else {\n"
    "        float d = sub * field * (tex2D(t3, uv + frac(t * float2(0.02, 0.35))).r +\n"
    "                                 tex2D(t3, uv + frac(t * float2(-0.03, 0.20))).r);\n"
    "        float gu = a + (uTrinity.y == 3.0 ? 0.0 : m.g * d * d);\n"
    "        color = tex2D(t4, float2(gu, 0.5)).rgb * (1.5 + m.b);\n"
    "        float4 sm = tex2D(t5, uv);\n"
    "        float3 ramp = tex2D(t6, float2(sm.r + sm.g * n, 0.0)).rgb;\n"
    "        color = lerp(ramp, color, ramp.b);\n"
    "    }\n"
    "    if (coverage * uTrinity.z < 0.2) discard;\n"
    "    color *= float3(1, uTrinityTint.w, uTrinityTint.w);\n"
    "    return uTrinity.w > 0.5 ? float4(0, 0, 0, 0) : float4(sqrt(color) * uTrinityTint.rgb, 1);\n"
    "}\n";

/* Trinity's flowers; matches PETAL_F in shaders_gl.c. */
static const char PETAL_F[] =
    "half4 main(float2 uv : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D t0 : TEXUNIT0, uniform sampler2D t1 : TEXUNIT1, uniform sampler2D t2 : TEXUNIT2,\n"
    "           uniform sampler2D t3 : TEXUNIT3, uniform sampler2D t4 : TEXUNIT4, uniform sampler2D t5 : TEXUNIT5,\n"
    "           uniform float4 uTrinity, uniform half4 uTrinityTint)\n"
    "{\n"
    "    half4 c = tex2D(t0, uv);\n"
    "    if (tex2D(t1, float2(uv.x * uTrinity.z + uTrinity.y, uv.y)).r * c.a < 0.1h) discard;\n"
    "    if (uTrinity.w > 0.5f) return half4(0, 0, 0, 0);\n"
    "    half3 glow = tex2D(t2, uv + float2(0.0f, frac(0.21f * uTrinity.x))).rgb *\n"
    "                 tex2D(t3, uv - float2(frac(0.3f * uTrinity.x), 0.0f)).rgb * tex2D(t4, uv).rgb;\n"
    "    half3 d = c.rgb * c.rgb + glow;\n"
    "    half4 l = tex2D(t5, vLightcoord);\n"
    "    half3 lin = d * l.rgb * 2.0h + l.a * sqrt(sqrt(d));\n"
    "    return half4(sqrt(lin) * uTrinityTint.rgb, 0.0h);\n"
    "}\n";

/* Character toon shading (tools/export_character.py shade_lut), as the desktop: the LUT at (N.L, N.V) holds the
   cel-ramp diffuse factor / 2 (rgb) and the rim term (a); uRim = Rim_color and the alpha cutoff,
   uTint = colour multiplier, uPhoton = glow and a switch to use a distinct photon mask instead of diffuse alpha.
   Pairs with lit_v. */
static const char CHAR_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D shade : TEXUNIT1,\n"
    "           uniform sampler2D photonMask : TEXUNIT2, uniform half4 uRim, uniform half4 uTint, uniform half4 uPhoton)\n"
    "{\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    "    if (c.a < uRim.a) discard;\n"
    "    half4 l = tex2D(shade, vLightcoord);\n"
    "    half mask = uPhoton.a > 0.5h ? 1.0h - tex2D(photonMask, vTexcoord).a : 2.0h - 2.0h * c.a;\n"
    "    half3 p = mask * uPhoton.rgb;\n"
    "    half3 lin = c.rgb * c.rgb * l.rgb * 2.0h + l.a * uRim.rgb * sqrt(c.rgb) + p;\n"
    "    return half4(sqrt(lin) * uTint.rgb, uTint.a < 1.0h ? uTint.a : " EMISSION_SHARE("p", "lin") ");\n"
    "}\n";

/* Playable Ray's W08 foreground. Match RAY_CLOAK_F in shaders_gl.c. */
static const char RAY_CLOAK_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D shade : TEXUNIT1,\n"
    "           uniform half4 uCloakRim, uniform half4 uCloakTint) {\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    "    if (c.a < uCloakRim.a) discard;\n"
    "    half rim = tex2D(shade, vLightcoord).a;\n"
    "    half3 foreground = 0.125h * c.rgb * c.rgb + rim * uCloakRim.rgb * sqrt(c.rgb);\n"
    "    half coverage = uCloakRim.a < 0.0h ? c.a : 1.0h;\n"
    "    return half4(sqrt(foreground) * uCloakTint.rgb, coverage * uCloakTint.a);\n"
    "}\n";

/* Blended ph_Glass: masked photon materials keep the rim out of coverage. */
static const char CHAR_GLASS_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D shade : TEXUNIT1,\n"
    "           uniform sampler2D photonMask : TEXUNIT2, uniform half4 uRim, uniform half4 uTint, uniform half4 uPhoton)\n"
    "{\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    "    half4 l = tex2D(shade, vLightcoord);\n"
    "    bool masked = uPhoton.a > 0.5h;\n"
    "    half mask = masked ? 1.0h - tex2D(photonMask, vTexcoord).a : 1.0h;\n"
    "    half3 lin = c.rgb * c.rgb * l.rgb * 2.0h + l.a * uRim.rgb * sqrt(c.rgb) + mask * uPhoton.rgb;\n"
    "    half alpha = masked ? c.a * uTint.a : c.a + l.a * (1.0h - c.a);\n"
    "    return half4(sqrt(lin) * uTint.rgb, alpha);\n"
    "}\n";

/* Half colour math; the LUT coordinates stay float (256 texels across). */
static const char GRADE_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D diffuse : TEXUNIT0,\n"
    "           uniform sampler2D lut : TEXUNIT1)\n"
    "{\n"
    "    half3 c = saturate((half3)tex2D(diffuse, vTexcoord).rgb) * 15.0h;\n"
    "    half slice = floor(c.b);\n"
    "    float2 uv = float2(((float)slice * 16.0f + (float)c.r + 0.5f) / 256.0f, ((float)c.g + 0.5f) / 16.0f);\n"
    "    float2 uv2 = float2(uv.x + (slice < 14.5h ? 0.0625f : 0.0f), uv.y);\n"
    "    half3 lo = (half3)tex2D(lut, uv).rgb, hi = (half3)tex2D(lut, uv2).rgb;\n"
    "    return half4(lerp(lo, hi, c.b - slice), 1.0h);\n"
    "}\n";

/* The bloom targets hold sqrt(linear / 8): HDR electric glow fits and dim halos keep their precision. 16 taps 2
   source pixels apart: the 128x80 target's texel covers 7.5x6.8 of them. Single-channel colours (a lit red carpet)
   count less: the original only blooms HDR values above 1, which the LDR scene cannot tell apart. The scene's alpha is
   its emission mask (0 = lit surface): only emitters bloom. */
static const char BLOOM_EXTRACT_F[] =
    "half3 bright(uniform sampler2D image, float2 uv, half threshold) {\n"
    "    half4 t = tex2D(image, uv); half3 color = t.rgb * t.rgb;\n"
    "    half peak = max(color.r, max(color.g, color.b)), lo = min(color.r, min(color.g, color.b));\n"
    "    half p = min(peak, 0.55h * peak + 2.0h * (color.r + color.g + color.b - peak - lo));\n"
    "    return color * (max(p - threshold, 0.0h) * t.a / max(peak, 0.0001h));\n"
    "}\n"
    "half3 four(uniform sampler2D image, float2 uv, float2 stepUV, half threshold) {\n"
    "    return bright(image, uv - stepUV * float2(3.0f, 0.0f), threshold) +\n"
    "        bright(image, uv - stepUV * float2(1.0f, 0.0f), threshold) +\n"
    "        bright(image, uv + stepUV * float2(1.0f, 0.0f), threshold) +\n"
    "        bright(image, uv + stepUV * float2(3.0f, 0.0f), threshold);\n"
    "}\n"
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D image : TEXUNIT0, uniform float4 uBloom) {\n"
    "    float2 stepUV = uBloom.xy;\n"
    "    half threshold = (half)uBloom.z;\n"
    "    half3 total = four(image, vTexcoord - stepUV * float2(0.0f, 3.0f), stepUV, threshold) +\n"
    "        four(image, vTexcoord - stepUV * float2(0.0f, 1.0f), stepUV, threshold) +\n"
    "        four(image, vTexcoord + stepUV * float2(0.0f, 1.0f), stepUV, threshold) +\n"
    "        four(image, vTexcoord + stepUV * float2(0.0f, 3.0f), stepUV, threshold);\n"
    "    return half4(sqrt(total * (0.0078125h / max(1.0h - threshold, 0.0001h))), 1.0h);\n"
    "}\n";

/* The 256x160 extract (4 taps): the fallback when bloom_extract_mask_f does not compile. */
static const char BLOOM_EXTRACT4_F[] =
    "half3 bright(uniform sampler2D image, float2 uv, half threshold) {\n"
    "    half4 t = tex2D(image, uv); half3 color = t.rgb * t.rgb;\n"
    "    half peak = max(color.r, max(color.g, color.b)), lo = min(color.r, min(color.g, color.b));\n"
    "    half p = min(peak, 0.55h * peak + 2.0h * (color.r + color.g + color.b - peak - lo));\n"
    "    return color * (max(p - threshold, 0.0h) * t.a / max(peak, 0.0001h));\n"
    "}\n"
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D image : TEXUNIT0, uniform float4 uBloom) {\n"
    "    float2 stepUV = uBloom.xy;\n"
    "    half threshold = (half)uBloom.z;\n"
    "    return half4(sqrt((bright(image, vTexcoord - stepUV, threshold) +\n"
    "        bright(image, vTexcoord + stepUV, threshold) +\n"
    "        bright(image, vTexcoord + float2(stepUV.x, -stepUV.y), threshold) +\n"
    "        bright(image, vTexcoord + float2(-stepUV.x, stepUV.y), threshold)) *\n"
    "        (0.03125h / max(1.0h - threshold, 0.0001h))), 1.0h);\n"
    "}\n";

/* One 5x5 pass at whole-texel steps (uBloom.xy = one texel): the old horizontal + vertical 9-tap passes' kernel per
   texel, one render target fewer. */
static const char BLOOM_BLUR_F[] =
    "half3 tap(uniform sampler2D image, float2 uv) { half3 c = tex2D(image, uv).rgb; return c * c; }\n"
    "half3 line5(uniform sampler2D image, float2 uv, float2 d) {\n"
    "    return tap(image, uv) * 0.4216216h + (tap(image, uv + d) + tap(image, uv - d)) * 0.2459459h +\n"
    "        (tap(image, uv + d * 2.0f) + tap(image, uv - d * 2.0f)) * 0.0432432h;\n"
    "}\n"
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D image : TEXUNIT0, uniform float4 uBloom) {\n"
    "    float2 dx = float2(uBloom.x, 0.0f), dy = float2(0.0f, uBloom.y);\n"
    "    half3 color = line5(image, vTexcoord, dx) * 0.4216216h +\n"
    "        (line5(image, vTexcoord + dy, dx) + line5(image, vTexcoord - dy, dx)) * 0.2459459h +\n"
    "        (line5(image, vTexcoord + dy * 2.0f, dx) + line5(image, vTexcoord - dy * 2.0f, dx)) * 0.0432432h;\n"
    "    return half4(sqrt(color), 1.0h);\n"
    "}\n";

/* Pair the outer weights of the 5x5 kernel using bilinear fetches. Interpolating sqrt-encoded
   light slightly dims isolated outer halos; the elevator keeps its soft glow with nine reads. */
static const char BLOOM_PRISON_F[] =
    "half3 tap(uniform sampler2D image, float2 uv) { half3 c = tex2D(image, uv).rgb; return c * c; }\n"
    "half3 line3(uniform sampler2D image, float2 uv, float2 d) {\n"
    "    return tap(image, uv) * 0.4216216h +\n"
    "        (tap(image, uv + d) + tap(image, uv - d)) * 0.2891891h;\n"
    "}\n"
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D image : TEXUNIT0, uniform float4 uBloom) {\n"
    "    float2 dx = float2(uBloom.x * 1.1495327f, 0.0f), dy = float2(0.0f, uBloom.y * 1.1495327f);\n"
    "    half3 color = line3(image, vTexcoord, dx) * 0.4216216h +\n"
    "        (line3(image, vTexcoord + dy, dx) + line3(image, vTexcoord - dy, dx)) * 0.2891891h;\n"
    "    return half4(sqrt(color), 1.0h);\n"
    "}\n";

/* uBloom.rgb = sqrt(the stage's bloom tint * strength * 8) (main.c bloom_stage; the bloom target's HDR scale).
   sqrt(base^2 + glow^2) as max + 0.414 min (within 8.3%): no per-pixel square root in the full-screen pass. */
static const char BLOOM_COMBINE_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D image : TEXUNIT0,\n"
    "           uniform sampler2D lut : TEXUNIT1, uniform sampler2D bloom : TEXUNIT2, uniform float4 uBloom) {\n"
    "    half3 base = (half3)tex2D(image, vTexcoord).rgb, glow = (half3)tex2D(bloom, vTexcoord).rgb * (half3)uBloom.rgb;\n"
    "    half3 c = saturate(max(base, glow) + min(base, glow) * 0.414h) * 15.0h;\n"
    "    half slice = floor(c.b);\n"
    "    float2 uv = float2(((float)slice * 16.0f + (float)c.r + 0.5f) / 256.0f, ((float)c.g + 0.5f) / 16.0f);\n"
    "    float2 uv2 = float2(uv.x + (slice < 14.5h ? 0.0625f : 0.0f), uv.y);\n"
    "    half3 lo = (half3)tex2D(lut, uv).rgb, hi = (half3)tex2D(lut, uv2).rgb;\n"
    "    return half4(lerp(lo, hi, c.b - slice), 1.0h);\n"
    "}\n";

/* The same without the grading LUT (ungraded stages). */
static const char BLOOM_PLAIN_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D image : TEXUNIT0,\n"
    "           uniform sampler2D bloom : TEXUNIT2, uniform float4 uBloom) {\n"
    "    half3 base = tex2D(image, vTexcoord).rgb, glow = tex2D(bloom, vTexcoord).rgb * (half3)uBloom.rgb;\n"
    "    return half4(max(base, glow) + min(base, glow) * 0.414h, 1.0h);\n"
    "}\n";

/* lit_f / lit_masked_f / lit_fog_f with the projectile lights (src/dyn_lights.h) in the same draw: DYN4_F's / DYN1_F's
   light added to the lightmap in linear, then the fog (uFog = 0, 0, 0, 1 without). Pairs with spot_local_v. */
#define LIT_DYN_SIGNATURE(LIGHTS)                                                                                   \
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float3 vWorld : TEXCOORD2,\n"         \
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n" LIGHTS              \
    "           uniform half4 uTint, uniform float4 uEye, uniform half4 uFog)\n"
#define LIT_DYN4_UNIFORMS                                                                                           \
    "           uniform float4 uLight0, uniform float4 uLight1, uniform float4 uLight2, uniform float4 uLight3,\n" \
    "           uniform float4 uColor0, uniform float4 uColor1, uniform float4 uColor2, uniform float4 uColor3,\n"
#define LIT_DYN1_UNIFORMS "           uniform float4 uLight0, uniform float4 uColor0,\n"
#define LIT_DYN4_ADD                                                                                                \
    "    float3 n = cross(ddx(vWorld), ddy(vWorld));\n"                                                            \
    "    float f = dot(n, uEye.xyz - vWorld) < 0.0f ? -1.0f : 1.0f;\n"                                              \
    "    float3 L0 = uLight0.xyz - vWorld, L1 = uLight1.xyz - vWorld, L2 = uLight2.xyz - vWorld, L3 = uLight3.xyz - vWorld;\n" \
    "    float4 d2 = float4(dot(L0, L0), dot(L1, L1), dot(L2, L2), dot(L3, L3));\n"                                \
    "    float4 a = saturate(1.0f - d2 * float4(uLight0.w, uLight1.w, uLight2.w, uLight3.w));\n"                    \
    "    float4 nl = saturate(float4(dot(n, L0), dot(n, L1), dot(n, L2), dot(n, L3)) * f *\n"                       \
    "                        rsqrt(max(d2 * dot(n, n), 1e-12f)));\n"                                                \
    "    half4 w = (half4)(a * a * nl);\n"                                                                          \
    "    half3 add = (half3)uColor0.rgb * w.x + (half3)uColor1.rgb * w.y + (half3)uColor2.rgb * w.z +\n"            \
    "        (half3)uColor3.rgb * w.w;\n"
#define LIT_DYN1_ADD                                                                                                \
    "    float3 n = cross(ddx(vWorld), ddy(vWorld));\n"                                                            \
    "    float3 L = uLight0.xyz - vWorld;\n"                                                                        \
    "    float d2 = dot(L, L);\n"                                                                                   \
    "    float a = saturate(1.0f - d2 * uLight0.w);\n"                                                              \
    "    float nl = dot(n, L);\n"                                                                                   \
    "    if (dot(n, uEye.xyz - vWorld) < 0.0f) nl = -nl;\n"                                                         \
    "    half3 add = (half3)uColor0.rgb * (half)(a * a * saturate(nl * rsqrt(max(d2 * dot(n, n), 1e-12f))));\n"
#define LIT_DYN_OUT                                                                                                 \
    "    half3 m = (half3)tex2D(lightmap, vLightcoord).rgb * uTint.rgb;\n"                                         \
    "    half3 l = c.rgb * c.rgb * (m * m + add);\n"                                                                \
    "    return half4(sqrt(l * uFog.a + uFog.rgb), uTint.a);\n"

static const char LIT_DYN4_F[] =
    LIT_DYN_SIGNATURE(LIT_DYN4_UNIFORMS) "{\n    half4 c = tex2D(diffuse, vTexcoord);\n" LIT_DYN4_ADD LIT_DYN_OUT "}\n";
static const char LIT_DYN4_MASKED_F[] =
    LIT_DYN_SIGNATURE(LIT_DYN4_UNIFORMS) "{\n    half4 c = tex2D(diffuse, vTexcoord);\n    if (c.a < 0.5h) discard;\n"
    LIT_DYN4_ADD LIT_DYN_OUT "}\n";
static const char LIT_DYN1_F[] =
    LIT_DYN_SIGNATURE(LIT_DYN1_UNIFORMS) "{\n    half4 c = tex2D(diffuse, vTexcoord);\n" LIT_DYN1_ADD LIT_DYN_OUT "}\n";
static const char LIT_DYN1_MASKED_F[] =
    LIT_DYN_SIGNATURE(LIT_DYN1_UNIFORMS) "{\n    half4 c = tex2D(diffuse, vTexcoord);\n    if (c.a < 0.5h) discard;\n"
    LIT_DYN1_ADD LIT_DYN_OUT "}\n";

/* Only the broad elevator lamp: interpolate its energy instead of reconstructing normals per fragment. */
static const char PRISON_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, float4 aNormal,\n"
    "          uniform float4x4 wvp, uniform float4 uOrigin, uniform float4 uLight0,\n"
    "          uniform float4 uColor0, uniform float4 uEye, out float4 position : POSITION,\n"
    "          out float2 uv : TEXCOORD0, out float2 lm : TEXCOORD1, out half3 energy : TEXCOORD2) {\n"
    "    position = mul(float4(aPosition, 1.0f), wvp);\n"
    "    uv = aTexcoord; lm = aLightcoord;\n"
    "    float3 p = aPosition - uOrigin.xyz, n = aNormal.xyz * 255.0f - 128.0f;\n"
    "    float3 L = uLight0.xyz - p;\n"
    "    float d2 = dot(L, L), a = saturate(1.0f - d2 * uLight0.w);\n"
    "    float f = dot(n, uEye.xyz - p) < 0.0f ? -1.0f : 1.0f;\n"
    "    float nl = saturate(dot(n, L) * f * rsqrt(max(d2 * dot(n, n), 1e-12f)));\n"
    "    energy = (half3)(uColor0.rgb * (a * a * nl));\n"
    "}\n";
#define PRISON_F_SOURCE(ALPHA_TEST) \
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, half3 add : TEXCOORD2,\n" \
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n" \
    "           uniform half4 uTint, uniform half4 uFog) {\n" \
    "    half4 c = tex2D(diffuse, vTexcoord);\n" ALPHA_TEST LIT_DYN_OUT "}\n"
static const char PRISON_F[] = PRISON_F_SOURCE("");
static const char PRISON_MASKED_F[] = PRISON_F_SOURCE("    if (c.a < 0.5h) discard;\n");

/* sun_f with the projectile lights in the same draw (as lit_dyn*_f); the vertex shader adds vWorld to sun_split_v. */
static const char SUN_SPOT_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, float4 aSun, uniform float4x4 wvp,\n"
    "          uniform float4 uOrigin, float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0,\n"
    "          float2 out vLightcoord : TEXCOORD1, float2 out vShadow : TEXCOORD2, half out vNdl : TEXCOORD3,\n"
    "          float3 out vWorld : TEXCOORD4)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vLightcoord = aLightcoord;\n"
    "    vShadow = aSun.xy;\n"
    "    vNdl = aSun.z;\n"
    "    vWorld = aPosition - uOrigin.xyz;\n"
    "}\n";
#define SUN_DYN_SIGNATURE(LIGHTS)                                                                                  \
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float2 vShadow : TEXCOORD2,\n"      \
    "           half vNdl : TEXCOORD3, float3 vWorld : TEXCOORD4, uniform sampler2D diffuse : TEXUNIT0,\n"         \
    "           uniform sampler2D lightmap : TEXUNIT1, uniform sampler2D shadow : TEXUNIT2,\n" LIGHTS              \
    "           uniform half4 uTint, uniform half4 uSun, uniform half4 uDecode, uniform float4 uEye)\n"
#define SUN_DYN_OUT "    return half4(c.rgb * sqrt(l + add), 0.0h);\n"
static const char SUN_DYN4_F[] =
    SUN_DYN_SIGNATURE(LIT_DYN4_UNIFORMS) "{\n    half4 c = tex2D(diffuse, vTexcoord);\n" SUN_LIGHT LIT_DYN4_ADD SUN_DYN_OUT
    "}\n";
static const char SUN_DYN4_MASKED_F[] =
    SUN_DYN_SIGNATURE(LIT_DYN4_UNIFORMS) "{\n    half4 c = tex2D(diffuse, vTexcoord);\n    if (c.a < 0.5h) discard;\n"
    SUN_LIGHT LIT_DYN4_ADD SUN_DYN_OUT "}\n";
static const char SUN_DYN1_F[] =
    SUN_DYN_SIGNATURE(LIT_DYN1_UNIFORMS) "{\n    half4 c = tex2D(diffuse, vTexcoord);\n" SUN_LIGHT LIT_DYN1_ADD SUN_DYN_OUT
    "}\n";
static const char SUN_DYN1_MASKED_F[] =
    SUN_DYN_SIGNATURE(LIT_DYN1_UNIFORMS) "{\n    half4 c = tex2D(diffuse, vTexcoord);\n    if (c.a < 0.5h) discard;\n"
    SUN_LIGHT LIT_DYN1_ADD SUN_DYN_OUT "}\n";


/* Paired with the lit level vertex shader, as in shaders_gl.c. */
static const char RAY_MONITOR_F[] =
    "float3 monitorLinear(float3 c) {\n"
    "    return lerp(c / 12.92f, pow((c + 0.055f) / 1.055f, 2.4f), step(0.04045f, c));\n"
    "}\n"
    "half4 main(float2 uv : TEXCOORD0, uniform sampler2D picture : TEXUNIT0, uniform sampler2D scan : TEXUNIT1,\n"
    "           uniform sampler2D wave : TEXUNIT2, uniform sampler2D aux : TEXUNIT3, uniform float4 uRayMonitor) {\n"
    "    float t = uRayMonitor.x, mode = uRayMonitor.y;\n"
    "    float2 scanUV = mode < 2.5f ? uv * float2(1.0f, 2.0f) + float2(0.0f, frac(-t))\n"
    "                               : uv * 1.5f + float2(0.0f, frac(-0.5f * t));\n"
    "    float3 screen;\n"
    "    if (mode < 2.5f) {\n"
    "        screen = monitorLinear(tex2D(picture, uv).rgb) * monitorLinear(tex2D(wave, uv).rgb);\n"
    "    } else if (mode < 3.5f) {\n"
    "        float2 a = monitorLinear(tex2D(wave, uv + float2(0.0f, 0.10f) * t).rgb).rg;\n"
    "        float2 b = monitorLinear(tex2D(wave, uv + float2(0.10f, 0.15f) * t).rgb).rg;\n"
    "        screen = monitorLinear(tex2D(picture, uv + cos(0.31415927f * a * b)).rgb)\n"
    "               * monitorLinear(tex2D(aux, uv).rgb);\n"
    "    } else if (mode < 4.5f) {\n"
    "        float3 a = monitorLinear(tex2D(aux, uv + float2(4.0f, 1.0f) * t).rgb);\n"
    "        float3 b = monitorLinear(tex2D(aux, uv * 2.5f + float2(-1.0f, 6.0f) * t).rgb);\n"
    "        screen = dot(a + b, float3(0.3f, 0.59f, 0.11f));\n"
    "    } else {\n"
    "        float2 a = monitorLinear(tex2D(wave, uv * 0.2f + float2(0.0f, 0.05f) * t).rgb).rg;\n"
    "        float2 b = monitorLinear(tex2D(wave, uv * 0.2f + float2(0.05f, 0.20f) * t).rgb).rg;\n"
    "        float2 pictureUV = uv * float2(1.0f, uRayMonitor.z) + cos(1.25663706f * a * b);\n"
    "        screen = monitorLinear(tex2D(picture, pictureUV + float2(0.0f, uRayMonitor.w)).rgb);\n"
    "    }\n"
    "    float3 emissive = screen * 1.5f * monitorLinear(tex2D(scan, scanUV).rgb);\n"
    "    return half4((half3)pow(saturate(emissive), 1.0f / 2.2f), 1.0h);\n"
    "}\n";

/* From here on every shader has a fallback: a miss without the compiler is not an error. */
enum { TRINITY_XEL_INSTANCE_SHADER = 95, TRINITY_SKIN_SHADER, TRINITY_FAST_SHADER,
       CHAR_SOLID_SHADER = TRINITY_FAST_SHADER + TRINITY_FAST_PROGRAMS, COLO_WALL_SHADER, LIT_GLOW_SHADER,
       FX_MESH_SHADER = LIT_GLOW_SHADER + 4, PETAL_SHADER, CHALLENGE_BOX_SHADER,
       RAY_SPACE_SHADER, SHADER_COUNT = RAY_SPACE_SHADER + 3 };

/* GPU character skinning: up to four bones from uBones (3 rows per bone: output x, y, z = dot(row, (p, 1))), the toon
   LUT coordinates as character.c's skin_vertices (uLight.w = lit), uEye.w / uMouth.x = the CHAR_EYE / CHAR_MOUTH
   sections' v offset (aNormal.w 1 / .5).
   aBones is U8 (bone numbers), aWeights/aNormal U8N; normals are int8 + 128. Same outputs as lit_v. Most vertices have
   one bone: they read 3 rows instead of 12. */
static const char CHAR_SKIN_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aBones, float4 aWeights, float4 aNormal,\n"
    "          uniform float4x4 wvp, uniform float4 uLight, uniform float4 uEye, uniform float4 uMouth,\n"
    "          uniform float4 uBones[384] : BUFFER[0],\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float2 out vLightcoord : TEXCOORD1)\n"
    "{\n"
    "    int4 b = int4(floor(aBones * 3.0f + 0.5f));\n"
    "    float4 r0 = uBones[b.x], r1 = uBones[b.x + 1], r2 = uBones[b.x + 2];\n"
    "    if (aWeights.y > 0.0f) {\n"
    "        r0 = r0 * aWeights.x + uBones[b.y] * aWeights.y + uBones[b.z] * aWeights.z + uBones[b.w] * aWeights.w;\n"
    "        r1 = r1 * aWeights.x + uBones[b.y + 1] * aWeights.y + uBones[b.z + 1] * aWeights.z + uBones[b.w + 1] * aWeights.w;\n"
    "        r2 = r2 * aWeights.x + uBones[b.y + 2] * aWeights.y + uBones[b.z + 2] * aWeights.z + uBones[b.w + 2] * aWeights.w;\n"
    "    } else {\n"
    "        r0 *= aWeights.x; r1 *= aWeights.x; r2 *= aWeights.x;\n"
    "    }\n"
    "    float4 p = float4(aPosition, 1.0f);\n"
    "    float3 world = float3(dot(r0, p), dot(r1, p), dot(r2, p));\n"
    "    vPosition = mul(float4(world, 1.0f), wvp);\n"
    "    vTexcoord = float2(aTexcoord.x, aTexcoord.y + (aNormal.w > 0.75f ? uEye.w : aNormal.w > 0.25f ? uMouth.x : 0.0f));\n"
    "    float3 nb = aNormal.xyz * 255.0f - 128.0f;\n"
    "    float3 n = float3(dot(r0.xyz, nb), dot(r1.xyz, nb), dot(r2.xyz, nb));\n"
    "    float3 d = uEye.xyz - world;\n"
    "    float inv = rsqrt(max(dot(n, n), 1e-20f));\n"
    "    float ndl = clamp(dot(n, uLight.xyz) * inv, -1.0f, 1.0f);\n"
    "    float ndv = saturate(dot(n, d) * inv * rsqrt(max(dot(d, d), 1e-20f)));\n"
    "    vLightcoord = uLight.w > 0.5f ? float2(0.5f + ndl * 0.4921875f, 0.015625f + ndv * 0.96875f) : float2(0.5f, 0.5f);\n"
    "}\n";

/* GPU-skinned Trinity sections (trinity_shader.h): char_skin_v's pose and view cosine plus the scrolled coordinates. */
static const char TRINITY_SKIN_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float4 aBones, float4 aWeights, float4 aNormal,\n"
    "          uniform float4x4 wvp, uniform float4 uEye, uniform float4 uScrollA, uniform float4 uScrollB,\n"
    "          uniform float4 uScrollC, uniform float4 uBones[384] : BUFFER[0],\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float out vFacing : TEXCOORD1,\n"
    "          float2 out vScroll0 : TEXCOORD2, float2 out vScroll1 : TEXCOORD3, float2 out vScroll2 : TEXCOORD4,\n"
    "          float2 out vScroll3 : TEXCOORD5, float2 out vScroll4 : TEXCOORD6, float2 out vScroll5 : TEXCOORD7)\n"
    "{\n"
    "    int4 b = int4(floor(aBones * 3.0f + 0.5f));\n"
    "    float4 r0 = uBones[b.x], r1 = uBones[b.x + 1], r2 = uBones[b.x + 2];\n"
    "    if (aWeights.y > 0.0f) {\n"
    "        r0 = r0 * aWeights.x + uBones[b.y] * aWeights.y + uBones[b.z] * aWeights.z + uBones[b.w] * aWeights.w;\n"
    "        r1 = r1 * aWeights.x + uBones[b.y + 1] * aWeights.y + uBones[b.z + 1] * aWeights.z + uBones[b.w + 1] * aWeights.w;\n"
    "        r2 = r2 * aWeights.x + uBones[b.y + 2] * aWeights.y + uBones[b.z + 2] * aWeights.z + uBones[b.w + 2] * aWeights.w;\n"
    "    } else {\n"
    "        r0 *= aWeights.x; r1 *= aWeights.x; r2 *= aWeights.x;\n"
    "    }\n"
    "    float4 p = float4(aPosition, 1.0f);\n"
    "    float3 world = float3(dot(r0, p), dot(r1, p), dot(r2, p));\n"
    "    float3 nb = aNormal.xyz * 255.0f - 128.0f;\n"
    "    float3 n = float3(dot(r0.xyz, nb), dot(r1.xyz, nb), dot(r2.xyz, nb));\n"
    "    float3 d = uEye.xyz - world;\n"
    "    vPosition = mul(float4(world, 1.0f), wvp);\n"
    "    vFacing = saturate(dot(n, d) * rsqrt(max(dot(n, n), 1e-20f)) * rsqrt(max(dot(d, d), 1e-20f)));\n"
    "    vTexcoord = aTexcoord;\n"
    "    vScroll0 = aTexcoord + uScrollA.xy; vScroll1 = aTexcoord + uScrollA.zw;\n"
    "    vScroll2 = aTexcoord + uScrollB.xy; vScroll3 = aTexcoord + uScrollB.zw;\n"
    "    vScroll4 = aTexcoord + uScrollC.xy; vScroll5 = aTexcoord + uScrollC.zw;\n"
    "}\n";

#define SL_H "half"
#define SL_H2 "half2"
#define SL_H3 "half3"
#define SL_H4 "half4"
#define SL_F2 "float2"
#define SL_TEX "tex2D"
#define SL_MIX "lerp"
#define SL_N(x) #x "h"
#define SL_OUT(rgb) "    return half4(sqrt(" rgb ") * uTint.rgb, 1.0h);\n"
#define TRINITY_FAST_SOURCE(name, statements)                                                                       \
    static const char name##_source[] =                                                                             \
        "half4 main(float2 vTexcoord : TEXCOORD0, half vFacing : TEXCOORD1, float2 vScroll0 : TEXCOORD2,\n"         \
        "           float2 vScroll1 : TEXCOORD3, float2 vScroll2 : TEXCOORD4, float2 vScroll3 : TEXCOORD5,\n"       \
        "           float2 vScroll4 : TEXCOORD6, float2 vScroll5 : TEXCOORD7, uniform sampler2D t0 : TEXUNIT0,\n"   \
        "           uniform sampler2D t1 : TEXUNIT1, uniform sampler2D t2 : TEXUNIT2, uniform sampler2D t3 : TEXUNIT3,\n" \
        "           uniform sampler2D t4 : TEXUNIT4, uniform sampler2D t5 : TEXUNIT5, uniform sampler2D t6 : TEXUNIT6,\n" \
        "           uniform half4 uTint)\n{\n" statements "}\n";
TRINITY_FAST_LIST(TRINITY_FAST_SOURCE)

/* CHAR_F for sections without a cutoff: no discard, so hidden surfaces stay cheap; diffuse alpha is the photon mask. */
static const char CHAR_SOLID_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1,\n"
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D shade : TEXUNIT1,\n"
    "           uniform half4 uRim, uniform half4 uTint, uniform half4 uPhoton)\n"
    "{\n"
    "    half4 c = tex2D(diffuse, vTexcoord);\n"
    "    half4 l = tex2D(shade, vLightcoord);\n"
    "    half3 p = (2.0h - 2.0h * c.a) * uPhoton.rgb;\n"
    "    half3 lin = c.rgb * c.rgb * l.rgb * 2.0h + l.a * uRim.rgb * sqrt(c.rgb) + p;\n"
    "    return half4(sqrt(lin) * uTint.rgb, " EMISSION_SHARE("p", "lin") ");\n"
    "}\n";

/* Up to four projectile point lights in one additive pass (src/dyn_lights.h), each SPOT_F's point-light term, their
   light summed before the gamma step. uLightN = pos relative to uOrigin, 1/R^2; uColorN = colour; uTint.w = masked.
   N.L folds the face normal's length into the per-light rsqrt (no separate normalize). */
#define DYN4_SOURCE(ALPHA_TEST)                                                                                     \
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float3 vWorld : TEXCOORD2,\n"           \
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"                       \
    "           uniform float4 uLight0, uniform float4 uLight1, uniform float4 uLight2, uniform float4 uLight3,\n"     \
    "           uniform float4 uColor0, uniform float4 uColor1, uniform float4 uColor2, uniform float4 uColor3,\n"     \
    "           uniform float4 uTint, uniform float4 uEye)\n"                                                       \
    "{\n"                                                                                                         \
    "    float4 c = tex2D(diffuse, vTexcoord);\n" ALPHA_TEST                                                         \
    "    float3 n = cross(ddx(vWorld), ddy(vWorld));\n"                                                              \
    "    float f = dot(n, uEye.xyz - vWorld) < 0.0f ? -1.0f : 1.0f;\n"                                               \
    "    float3 L0 = uLight0.xyz - vWorld, L1 = uLight1.xyz - vWorld, L2 = uLight2.xyz - vWorld, L3 = uLight3.xyz - vWorld;\n" \
    "    float4 d2 = float4(dot(L0, L0), dot(L1, L1), dot(L2, L2), dot(L3, L3));\n"                                  \
    "    float4 a = saturate(1.0f - d2 * float4(uLight0.w, uLight1.w, uLight2.w, uLight3.w));\n"                      \
    "    float4 nl = saturate(float4(dot(n, L0), dot(n, L1), dot(n, L2), dot(n, L3)) * f *\n"                         \
    "                        rsqrt(max(d2 * dot(n, n), 1e-12f)));\n"                                                 \
    "    float4 w = a * a * nl;\n"                                                                                  \
    "    float3 add = uColor0.rgb * w.x + uColor1.rgb * w.y + uColor2.rgb * w.z + uColor3.rgb * w.w;\n"              \
    "    half3 m = (half3)tex2D(lightmap, vLightcoord).rgb * (half3)uTint.rgb;\n"                                       \
    "    return half4(c.rgb * (sqrt(m * m + (half3)add) - m), 0.0h);\n"                                               \
    "}\n"
static const char DYN4_F[] = DYN4_SOURCE("    if (uTint.w > 0.5f && c.a < 0.5f) discard;\n");
static const char DYN4_OPAQUE_F[] = DYN4_SOURCE("");

/* DYN4_F with one light: a lone light (Zk18's radius-1024 marble covers most of the screen) skips the three idle
   slots' math. Same result as DYN4_F with slots 1..3 black. */
#define DYN1_SOURCE(ALPHA_TEST)                                                                                     \
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float3 vWorld : TEXCOORD2,\n"           \
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"                       \
    "           uniform float4 uLight0, uniform float4 uColor0, uniform float4 uTint, uniform float4 uEye)\n"         \
    "{\n"                                                                                                         \
    "    float4 c = tex2D(diffuse, vTexcoord);\n" ALPHA_TEST                                                         \
    "    float3 n = cross(ddx(vWorld), ddy(vWorld));\n"                                                              \
    "    float3 L = uLight0.xyz - vWorld;\n"                                                                          \
    "    float d2 = dot(L, L);\n"                                                                                    \
    "    float a = saturate(1.0f - d2 * uLight0.w);\n"                                                               \
    "    float s = dot(n, L);\n"                                                                                     \
    "    if (dot(n, uEye.xyz - vWorld) < 0.0f) s = -s;\n"                                                            \
    "    float w = a * a * saturate(s * rsqrt(max(d2 * dot(n, n), 1e-12f)));\n"                                       \
    "    half3 m = (half3)tex2D(lightmap, vLightcoord).rgb * (half3)uTint.rgb;\n"                                       \
    "    return half4(c.rgb * (sqrt(m * m + (half3)(uColor0.rgb * w)) - m), 0.0h);\n"                                 \
    "}\n"
static const char DYN1_F[] = DYN1_SOURCE("    if (uTint.w > 0.5f && c.a < 0.5f) discard;\n");
static const char DYN1_OPAQUE_F[] = DYN1_SOURCE("");

/* The Prison's second group often contains two lights: do not evaluate two black padding slots. */
#define DYN2_SOURCE(ALPHA_TEST)                                                                                     \
    "half4 main(float2 vTexcoord : TEXCOORD0, float2 vLightcoord : TEXCOORD1, float3 vWorld : TEXCOORD2,\n"           \
    "           uniform sampler2D diffuse : TEXUNIT0, uniform sampler2D lightmap : TEXUNIT1,\n"                       \
    "           uniform float4 uLight0, uniform float4 uLight1, uniform float4 uColor0, uniform float4 uColor1,\n"     \
    "           uniform float4 uTint, uniform float4 uEye) {\n"                                                     \
    "    float4 c = tex2D(diffuse, vTexcoord);\n" ALPHA_TEST                                                         \
    "    float3 n = cross(ddx(vWorld), ddy(vWorld));\n"                                                              \
    "    float f = dot(n, uEye.xyz - vWorld) < 0.0f ? -1.0f : 1.0f;\n"                                               \
    "    float3 L0 = uLight0.xyz - vWorld, L1 = uLight1.xyz - vWorld;\n"                                             \
    "    float2 d2 = float2(dot(L0, L0), dot(L1, L1));\n"                                                           \
    "    float2 a = saturate(1.0f - d2 * float2(uLight0.w, uLight1.w));\n"                                          \
    "    float2 nl = saturate(float2(dot(n, L0), dot(n, L1)) * f * rsqrt(max(d2 * dot(n, n), 1e-12f)));\n"          \
    "    float2 w = a * a * nl;\n"                                                                                  \
    "    float3 add = uColor0.rgb * w.x + uColor1.rgb * w.y;\n"                                                      \
    "    half3 m = (half3)tex2D(lightmap, vLightcoord).rgb * (half3)uTint.rgb;\n"                                       \
    "    return half4(c.rgb * (sqrt(m * m + (half3)add) - m), 0.0h);\n"                                               \
    "}\n"
static const char DYN2_OPAQUE_F[] = DYN2_SOURCE("");
static const char DYN2_MASKED_F[] = DYN2_SOURCE("    if (c.a < 0.5f) discard;\n");

/* MN_Fogsheet (BATCH_FOG, src/material_fx.h): uFog = x, fogcontrast, TextureScaleV, Falloff. The engine blends the
   sheet in linear HDR: over a dark scene the display-space blend needs alpha^(1/2.2) (~sqrt) for the same result.
   Falloff fades the sheet as pow(|N.V|, Falloff) with the per-pixel view ray (vView = position - eye). */
static const char FOG_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, uniform float4x4 wvp, uniform float4 uEye,\n"
    "          float4 out vPosition : POSITION, float2 out vTexcoord : TEXCOORD0, float3 out vView : TEXCOORD1)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vTexcoord = aTexcoord;\n"
    "    vView = aPosition - uEye.xyz;\n"
    "}\n";

static const char FOG_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, float3 vView : TEXCOORD1, uniform sampler2D base : TEXUNIT0,\n"
    "           uniform sampler2D noise : TEXUNIT1, uniform float4 uFog)\n"
    "{\n"
    "    half4 c = tex2D(base, vTexcoord);\n"
    "    half n = (tex2D(noise, vTexcoord + float2(0.2f, -0.5f) * uFog.x).r +\n"
    "              tex2D(noise, vTexcoord * uFog.z - 0.2f * uFog.x).r) * 0.5h;\n"
    "    float3 normal = cross(ddx(vView), ddy(vView));\n"
    "    float facing = abs(dot(normal, vView)) * rsqrt(max(dot(normal, normal) * dot(vView, vView), 1e-20f));\n"
    "    half fade = uFog.w > 0.0f ? (half)pow(facing, uFog.w) : 1.0h;\n"
    "    return half4(c.rgb, sqrt(saturate(((n - 0.5h) * (half)uFog.y + 0.5h) * c.a) * fade));\n"
    "}\n";

/* M_EGP_A_PipeCell00 energy flow (BATCH_ENERGY, src/material_fx.h), additive: glow mask TEXUNIT0, energy 1,
   distortion 2; uEnergy = energy pan, distortion pan, tint, variant (0 PipeCell, 1 Prison, 2 generator: g selects the
   generator's unscaled uv, doubled distortion .rg and v pans). Gamma 2.2 approximated by 2. */
static const char ENERGY_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D mask : TEXUNIT0, uniform sampler2D energy : TEXUNIT1,\n"
    "           uniform sampler2D noise : TEXUNIT2, uniform float4 uEnergy)\n"
    "{\n"
    "    float g = saturate(uEnergy.w - 1.0f), p = saturate(uEnergy.w) - g;\n"
    "    float2 w = vTexcoord * float2(0.5f + 0.5f * g, 1.0f);\n"
    "    float4 n = tex2D(noise, (w + uEnergy.y * float2((1.0f - p) * (1.0f - g), p + g)) * (1.0f + g));\n"
    "    float2 d = lerp(n.gb, n.rg, g);\n"
    "    half3 e = (half3)tex2D(energy, w + uEnergy.x * float2(1.0f - g, g) + d).rgb;\n"
    "    e *= e;\n"
    "    half a = (half)((1.0f - vTexcoord.y) * (0.0667f + 0.2f * p));\n"
    "    half3 f = e + (1.0h - e) * a;\n"
    "    half3 o = (half3)tex2D(mask, vTexcoord).rgb * (half)uEnergy.z * sqrt(f);\n"
    "    return half4(o, max(o.r, max(o.g, o.b)));\n"
    "}\n";

/* M_EGP_A_PipeCell14_00 glowing pipes (BATCH_PIPE_GLOW, src/material_fx.h), additive: glow mask TEXUNIT0, energy 1,
   alpha pattern 2; uGlow = energy pan, pattern pan, tint. */
static const char PIPE_GLOW_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D mask : TEXUNIT0, uniform sampler2D energy : TEXUNIT1,\n"
    "           uniform sampler2D pattern : TEXUNIT2, uniform float4 uGlow)\n"
    "{\n"
    "    float2 uv = vTexcoord, p = float2(uGlow.y, 0.0f);\n"
    "    half3 f = (half3)tex2D(energy, uv + float2(uGlow.x, 0.0f)).rgb * (half3)tex2D(energy, uv * 1.5f + p).rgb *\n"
    "              (half3)tex2D(pattern, uv * float2(0.5f, 1.0f) + p).rgb *\n"
    "              (half3)tex2D(pattern, uv * float2(1.0f, 0.1f) + p).rgb;\n"
    "    half3 o = (half3)tex2D(mask, uv).rgb * (half)uGlow.z * f;\n"
    "    return half4(o, max(o.r, max(o.g, o.b)));\n"
    "}\n";

/* M_CH_BOX00's circuit lines and their two pulses (BATCH_CHALLENGE_BOX, src/material_fx.h), additive: mask TEXUNIT1;
   uBox = the two pans. Gamma 2.2 approximated by 2, the constants raised to 1 / 1.1 so the still lines keep their colour. */
static const char CHALLENGE_BOX_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D mask : TEXUNIT1, uniform float4 uBox)\n"
    "{\n"
    "    float2 uv = vTexcoord;\n"
    "    float2 turned = float2(dot(float2(0.086609f, -0.996242f), uv), dot(float2(0.996242f, 0.086609f), uv));\n"
    "    half4 m = tex2D(mask, uv);\n"
    "    half4 l = half4(m.rb, tex2D(mask, turned + float2(uBox.y, 0.0f)).g, tex2D(mask, uv + float2(uBox.x, 0.0f)).g);\n"
    "    l *= l;\n"
    "    half2 e = (1.225h * l.y * l.z + 1.269h * l.x * l.w) * (l.y * half2(0.5325h, 1.878h) + l.x * half2(0.1233h, 0.3347h)) +\n"
    "              m.a * half2(0.5325h, 1.18h);\n"
    "    e = sqrt(saturate(e));\n"
    "    return half4(0.0h, e, max(e.x, e.y));\n"
    "}\n";

static const char FOUNTAIN_F[] =
    "half4 main(float2 vTexcoord : TEXCOORD0, uniform sampler2D water : TEXUNIT0, uniform float4 uFountain)\n"
    "{\n"
    "    float t = uFountain.x;\n"
    "    bool basin = uFountain.y > 0.5f;\n"
    "    float2 a = basin ? 2.0f * vTexcoord + t * float2(0.1f, -0.1f) : vTexcoord + float2(0.0f, -t);\n"
    "    float2 b = vTexcoord + t * (basin ? float2(-0.1f, -0.15f) : float2(0.0f, -0.8f));\n"
    "    half4 c = tex2D(water, a);\n"
    "    half mask = c.a * tex2D(water, b).a;\n"
    "    return half4(c.rgb, basin ? saturate(0.3h + 3.0h * mask) : mask);\n"
    "}\n";

/* Gm12 big monitor (src/tutorial_monitor.h), as the desktop with gamma 2.2 approximated by 2. The image and scroll
   coordinates are affine in the texcoords, so the vertex shader computes them. */
static const char MONITOR_V[] =
    "void main(float3 aPosition, float2 aTexcoord, float2 aLightcoord, uniform float4x4 wvp, uniform float4 uUv,\n"
    "          uniform float4 uScroll, float4 out vPosition : POSITION, float2 out vImg : TEXCOORD0,\n"
    "          float2 out vUv : TEXCOORD1, float2 out vScan : TEXCOORD2, float2 out vText : TEXCOORD3)\n"
    "{\n"
    "    vPosition = mul(float4(aPosition, 1.0f), wvp);\n"
    "    vUv = uScroll.w > 0.5f ? aLightcoord : aTexcoord;\n"
    "    vImg = vUv * uUv.xy + uUv.zw;\n"
    "    vScan = vUv + uScroll.xy;\n"
    "    vText = aLightcoord + float2(uScroll.z, 0.0f);\n"
    "}\n";

/* News pictures: image TEXUNIT0 (+ flash from its alpha), flash masks 1 (channel uSelect), telop 2, scan/text 3. */
static const char MONITOR_NEWS_F[] =
    "half4 main(float2 vImg : TEXCOORD0, float2 vUv : TEXCOORD1, float2 vScan : TEXCOORD2, float2 vText : TEXCOORD3,\n"
    "           uniform sampler2D image : TEXUNIT0, uniform sampler2D flash : TEXUNIT1, uniform sampler2D telop : TEXUNIT2,\n"
    "           uniform sampler2D scan : TEXUNIT3, uniform half4 uFlash, uniform half4 uSelect)\n"
    "{\n"
    "    half4 i = tex2D(image, vImg);\n"
    "    half3 f = tex2D(flash, vImg).rgb;\n"
    "    half3 c = i.rgb * i.rgb + clamp(i.a * uFlash.x + dot(f * f, uSelect.rgb) * uFlash.y, 0.0h, 0.2h);\n"
    "    half4 t = tex2D(telop, vUv);\n"
    "    c = lerp(c, t.rgb * t.rgb, t.a);\n"
    "    half n = tex2D(scan, vText).r;\n"
    "    n *= n;\n"
    "    c = lerp(c, half3(n, n, n), n);\n"
    "    half g = tex2D(scan, vScan).g;\n"
    "    return half4(sqrt(max(c * saturate(g * g + 0.6h), 0.0h)), 1.0h);\n"
    "}\n";

/* Noise, live feed, last picture: image TEXUNIT0 lerped to white by uFlash.z, scan 1. */
static const char MONITOR_PLAIN_F[] =
    "half4 main(float2 vImg : TEXCOORD0, float2 vUv : TEXCOORD1, float2 vScan : TEXCOORD2, float2 vText : TEXCOORD3,\n"
    "           uniform sampler2D image : TEXUNIT0, uniform sampler2D scan : TEXUNIT1, uniform half4 uFlash)\n"
    "{\n"
    "    half3 x = tex2D(image, vImg).rgb;\n"
    "    x = saturate(lerp(x * x, half3(1.0h, 1.0h, 1.0h), uFlash.z));\n"
    "    if (uFlash.w > 0.5h) {\n"
    "        half3 n = tex2D(scan, vScan).rgb; n *= n;\n"
    "        if (uFlash.w > 7.5h) x = dot(x, half3(.3h, .59h, .11h)) * n;\n"
    "        else if (uFlash.w > 3.5h) {\n"
    "            if (uFlash.w < 4.5h) x = dot(x, half3(.3h, .59h, .11h));\n"
    "            if (uFlash.w < 5.5h) x *= half3(.28h, .76h, 1.0h);\n"
    "            if (uFlash.w > 6.5h) x = saturate(lerp(x, half3(1, 1, 1), n * uFlash.x));\n"
    "            else x *= saturate(n + .6h);\n"
    "        }\n"
    "        if (uFlash.w < 1.5h) x *= saturate(n + 0.6h);\n"
    "        else if (uFlash.w < 2.5h) x = saturate(lerp(x, half3(1, 1, 1), n * uFlash.x));\n"
    "        return half4(sqrt(x), 1.0h);\n"
    "    }\n"
    "    half g = tex2D(scan, vScan).g;\n"
    "    return half4(sqrt(x * saturate(g * g + 0.6h)), 1.0h);\n"
    "}\n";
static const char HUD_AURORA_F[] =
    HUD_AURORA_SHADER
    "float4 main(float2 vTexcoord : TEXCOORD0, uniform float4 uAurora) {\n"
    "    return float4(hud_aurora(vTexcoord, uAurora.x, uAurora.y), 0.0);\n"
    "}\n";

static const struct {
    const char *name, *source;
    int fragment;
} SHADERS[SHADER_COUNT] = {{"lit_v", LIT_V, 0}, {"lit_em_f", LIT_F, 1}, {"lit_masked_em_f", LIT_MASKED_F, 1},
                           {"tint_masked_f", TINT_MASKED_F, 1}, {"particle_v", PARTICLE_V, 0}, {"particle_f", PARTICLE_F, 1},
                           {"sun_uv_v", SUN_V, 0}, {"sun_sq_em_f", SUN_F, 1}, {"sun_sq_masked_em_f", SUN_MASKED_F, 1},
                           {"roof_v", ROOF_V, 0}, {"roof_sq_em_f", ROOF_F, 1}, {"fx_flame_v", FX_FLAME_V, 0},
                           {"fx_flame_edge_f", FX_FLAME_F, 1}, {"fx_smoke_pack_f", FX_SMOKE_F, 1}, {"sky_fast_em_f", SKY_F, 1},
                           {"led_em_f", LED_F, 1}, {"holo_fast_f", HOLO_F, 1}, {"spot_local_v", SPOT_V, 0}, {"spot_fold_f", SPOT_F, 1},
                           {"sky_far_v", SKY_V, 0}, {"fx_smoke_pack_v", FX_SMOKE_V, 0}, {"char_clip_photon_em_f", CHAR_F, 1},
                           {"ray_cloak_f", RAY_CLOAK_F, 1},
                           {"monitor_prison_v", MONITOR_V, 0}, {"monitor_news_f", MONITOR_NEWS_F, 1},
                           {"monitor_still_f", MONITOR_PLAIN_F, 1}, {"fx_explosion_sqv_f", FX_EXPLOSION_F, 1},
                           {"sun_emissive_sq_em_f", SUN_EMISSIVE_F, 1}, {"lit_emissive_em_f", LIT_EMISSIVE_F, 1},
                           {"fx_beam_hdr_f", FX_BEAM_F, 1}, {"lab_surface_f", LAB_F, 1}, {"spot2_vtx_f", SPOT2_F, 1},
                           {"uv_affine_v", BELT_V, 0}, {"char_glass_photon_f", CHAR_GLASS_F, 1},
                           {"sky01_far_v", SKY01_V, 0}, {"sky01_disc_em_f", SKY01_F, 1}, {"fog_sheet_view_f", FOG_F, 1},
                           {"dyn4_fold_f", DYN4_F, 1}, {"energy_flow3_em_f", ENERGY_F, 1}, {"pipe_glow_em_f", PIPE_GLOW_F, 1},
                           {"dyn1_f", DYN1_F, 1}, {"fx_fire_f", FX_FIRE_F, 1}, {"char_skin_face_v", CHAR_SKIN_V, 0},
                           {"lit_fog_em_f", LIT_FOG_F, 1}, {"lit_fog_masked_em_f", LIT_FOG_MASKED_F, 1},
                           {"lit_fog_emissive_em_f", LIT_FOG_EMISSIVE_F, 1}, {"fog_sheet_v", FOG_V, 0},
                           {"stage_grade_half_f", GRADE_F, 1}, {"bloom_extract_mask_f", BLOOM_EXTRACT_F, 1},
                           {"bloom_blur5_f", BLOOM_BLUR_F, 1}, {"bloom_combine_amb_f", BLOOM_COMBINE_F, 1},
                           {"fx_xell_uv_f", FX_XELL_F, 1}, {"fx_xell_v", FX_XELL_V, 0}, {"spot2_vtx_v", SPOT2_V, 0},
                           {"fx_electric_hdr_v", FX_ELECTRIC_V, 0}, {"fx_electric_hdr_f", FX_ELECTRIC_F, 1},
                           {"fx_pyro_v", FX_PYRO_V, 0}, {"fx_pyro_em_f", FX_PYRO_F, 1},
                           {"fx_electric_bloom_f", FX_ELECTRIC_GLOW_F, 1}, {"bloom_plain_amb_f", BLOOM_PLAIN_F, 1},
                           {"bloom_extract4_mask_f", BLOOM_EXTRACT4_F, 1}, {"lit_dyn4_half_f", LIT_DYN4_F, 1},
                           {"lit_dyn4_masked_half_f", LIT_DYN4_MASKED_F, 1}, {"lit_dyn1_half_f", LIT_DYN1_F, 1},
                           {"lit_dyn1_masked_half_f", LIT_DYN1_MASKED_F, 1}, {"sun_spot_v", SUN_SPOT_V, 0},
                           {"sun_dyn4_sq_f", SUN_DYN4_F, 1}, {"sun_dyn4_masked_sq_f", SUN_DYN4_MASKED_F, 1},
                           {"sun_dyn1_sq_f", SUN_DYN1_F, 1}, {"sun_dyn1_masked_sq_f", SUN_DYN1_MASKED_F, 1},
                           {"hud_aurora_f", HUD_AURORA_F, 1},
                           {"dyn4_opaque_f", DYN4_OPAQUE_F, 1}, {"dyn1_opaque_f", DYN1_OPAQUE_F, 1},
                           {"dyn2_opaque_f", DYN2_OPAQUE_F, 1}, {"dyn2_masked_f", DYN2_MASKED_F, 1},
                           {"prison_vertex_row_v", PRISON_V, 0}, {"prison_vertex_f", PRISON_F, 1},
                           {"prison_vertex_masked_f", PRISON_MASKED_F, 1},
                           {"bloom_prison9_f", BLOOM_PRISON_F, 1}, {"fx_ray_wave_f", FX_RAY_WAVE_F, 1},
                           {"ray_monitor_f", RAY_MONITOR_F, 1}, {"ray_helmet_cutout_f", RAY_HELMET_F, 1},
                           {"fx_ray_ice_f", FX_RAY_ICE_F, 1}, {"fx_ray_cloak_flash_f", FX_RAY_CLOAK_FLASH_F, 1},
                           {"fx_updraft_f", FX_UPDRAFT_F, 1}, {"trinity_f", TRINITY_F, 1},
                           {"fx_trinity_xel_f", FX_TRINITY_XEL_F, 1}, {"colo_backdrop_fog_f", COLO_FOG_F, 1},
                           {"fountain_f", FOUNTAIN_F, 1}, {"fx_bs16_puck_f", FX_BS16_PUCK_F, 1},
                           {"beam_box_v", BEAM_BOX_V, 0}, {"beam_trail_v", BEAM_TRAIL_V, 0},
                           {"beam_square_v", BEAM_SQUARE_V, 0}, {"beam_box_f", BEAM_BOX_F, 1},
                           {"beam_square_f", BEAM_SQUARE_F, 1},
                           [TRINITY_XEL_INSTANCE_SHADER] = {"fx_trinity_xel_instance_v", FX_TRINITY_XEL_INSTANCE_V, 0},
                           {"trinity_skin_v", TRINITY_SKIN_V, 0},
#define TRINITY_FAST_ENTRY(name, statements) {#name "_f", name##_source, 1},
                           TRINITY_FAST_LIST(TRINITY_FAST_ENTRY)
#undef TRINITY_FAST_ENTRY
                           [CHAR_SOLID_SHADER] = {"char_solid_photon_em_f", CHAR_SOLID_F, 1},
                           {"colo_wall_f", COLO_WALL_F, 1}, {"lit_glow1_f", LIT_GLOW1_F, 1},
                           {"lit_glow2_f", LIT_GLOW2_F, 1}, {"lit_glow1_fog_f", LIT_GLOW1_FOG_F, 1},
                           {"lit_glow2_fog_f", LIT_GLOW2_FOG_F, 1},
                           {"fx_mesh_instance_v", FX_MESH_INSTANCE_V, 0},
                           [PETAL_SHADER] = {"trinity_petal_f", PETAL_F, 1},
                           {"challenge_box_f", CHALLENGE_BOX_F, 1},
                           [RAY_SPACE_SHADER] = {"fx_ray_space_f", FX_RAY_SPACE_F, 1},
                           {"fx_ray_space_v", FX_RAY_SPACE_V, 0}, {"fx_ray_beam_f", FX_RAY_BEAM_F, 1}};

static SceShaccCgSourceFile g_source;

static SceShaccCgSourceFile *open_source(const char *name, const SceShaccCgSourceLocation *from,
                                         const SceShaccCgCompileOptions *options, const char **error) {
    (void)name, (void)from, (void)options, (void)error;
    return &g_source;
}

static void *shacc_malloc(unsigned int size) { return malloc(size); }

/* The source's hash (FNV-1a) is part of the file name: a changed shader never loads its old program. */
static void program_path(char *path, size_t size, const char *dir, int index) {
    uint32_t hash = 2166136261u;
    for (const char *c = SHADERS[index].source; *c; c++) hash = (hash ^ (uint8_t)*c) * 16777619u;
    snprintf(path, size, "%s/%s-%08x.gxp", dir, SHADERS[index].name, (unsigned)hash);
}

static SceGxmProgram *load_program(const char *dir, int index) {
    char path[128];
    program_path(path, sizeof(path), dir, index);
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    SceGxmProgram *p = size > 0 ? malloc((size_t)size) : NULL;
    if (!p || fread(p, 1, (size_t)size, f) != (size_t)size || sceGxmProgramCheck(p) != 0 ||
        sceGxmProgramGetSize(p) != (unsigned)size) {
        free(p);
        p = NULL;
    }
    fclose(f);
    return p;
}

static SceGxmProgram *compile(int index, char *error, size_t error_size) {
    g_source = (SceShaccCgSourceFile){SHADERS[index].name, SHADERS[index].source, (SceUInt32)strlen(SHADERS[index].source)};
    SceShaccCgCallbackList callbacks;
    sceShaccCgInitializeCallbackList(&callbacks, SCE_SHACCCG_TRIVIAL);
    callbacks.openFile = open_source;
    SceShaccCgCompileOptions options;
    sceShaccCgInitializeCompileOptions(&options);
    options.mainSourceFile = g_source.fileName;
    options.targetProfile = SHADERS[index].fragment ? SCE_SHACCCG_PROFILE_FP : SCE_SHACCCG_PROFILE_VP;
    options.entryFunctionName = "main";
    options.useFx = 1;
    options.optimizationLevel = 3;
    options.useFastmath = 1;
    options.warningLevel = 1;
    const SceShaccCgCompileOutput *out = sceShaccCgCompileProgram(&options, &callbacks, 0);
    SceGxmProgram *p = NULL;
    if (out && out->programData && out->programSize) {
        p = malloc(out->programSize);
        if (p) memcpy(p, out->programData, out->programSize);
    } else {
        const char *msg = out && out->diagnosticCount > 0 ? out->diagnostics[0].message : "no output";
        const int line = out && out->diagnosticCount > 0 && out->diagnostics[0].location ?
                         out->diagnostics[0].location->lineNumber : 0;
        if (error) {
            const size_t used = strlen(error);
            snprintf(error + used, error_size - used, "%s%s [line %d] %s", used ? ", " : "", SHADERS[index].name, line,
                     msg);
        }
        FILE *log = fopen(CACHE_DIR "/errors.txt", "a");
        if (log) {
            fprintf(log, "%s:", SHADERS[index].name);
            for (int d = 0; out && d < out->diagnosticCount; d++)
                fprintf(log, " [line %d] %s", out->diagnostics[d].location ? out->diagnostics[d].location->lineNumber : 0,
                        out->diagnostics[d].message);
            if (!out || !out->diagnosticCount) fprintf(log, " %s", msg);
            fputc('\n', log);
            fclose(log);
        }
    }
    if (out) sceShaccCgDestroyCompileOutput(out);
    if (p) {
        char path[128];
        program_path(path, sizeof(path), CACHE_DIR, index);
        FILE *f = fopen(path, "wb");
        if (f) {
            fwrite(p, 1, sceGxmProgramGetSize(p), f);
            fclose(f);
        }
    }
    return p;
}

int lit_shaders_load_with_progress(LitShaders *s, ShaderLoadProgress report, void *user) {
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
                                                 &s->bloom_prison, &s->ray_wave_fragment, &s->ray_monitor_fragment,
                                                 &s->ray_helmet_fragment, &s->ray_ice_fragment,
                                                 &s->ray_cloak_flash_fragment, &s->updraft_fragment, &s->trinity_fragment,
                                                 &s->trinity_xel_fragment, &s->colo_fog_fragment, &s->fountain_fragment,
                                                 &s->bs16_puck_fragment, &s->beam_box_vertex, &s->beam_trail_vertex,
                                                 &s->beam_square_vertex, &s->beam_box_fragment,
                                                 &s->beam_square_fragment,
                                                 [TRINITY_XEL_INSTANCE_SHADER] = &s->trinity_xel_instance_vertex,
                                                 [TRINITY_SKIN_SHADER] = &s->trinity_skin_vertex,
                                                 [CHAR_SOLID_SHADER] = &s->char_solid,
                                                 [COLO_WALL_SHADER] = &s->colo_wall,
                                                 [FX_MESH_SHADER] = &s->fx_mesh_vertex,
                                                 [PETAL_SHADER] = &s->petal_fragment,
                                                 [CHALLENGE_BOX_SHADER] = &s->challenge_box_fragment,
                                                 [RAY_SPACE_SHADER] = &s->ray_space_fragment,
                                                 &s->ray_space_vertex, &s->ray_beam_fragment};
    for (int i = 0; i < TRINITY_FAST_PROGRAMS; i++) slots[TRINITY_FAST_SHADER + i] = &s->trinity_fast[i];
    for (int i = 0; i < 4; i++) slots[LIT_GLOW_SHADER + i] = &s->lit_glow[i >> 1][i & 1];
    SceGxmProgram *programs[SHADER_COUNT] = {NULL};
    int missing = 0, optional = 0;
    for (int i = 0; i < SHADER_COUNT; i++) {
        if (!(programs[i] = load_program(BUNDLE_DIR, i))) programs[i] = load_program(CACHE_DIR, i);
        missing += !programs[i];
        optional += i >= TRINITY_XEL_INSTANCE_SHADER && !programs[i];
    }
    if (missing) {
        static const char *const modules[] = {"ur0:data/libshacccg.suprx", "ur0:data/external/libshacccg.suprx",
                                              "ux0:data/mn9vita/libshacccg.suprx"};
        SceUID mod = -1;
        for (unsigned m = 0; m < 3 && mod < 0; m++) mod = sceKernelLoadStartModule(modules[m], 0, NULL, 0, NULL, NULL);
        if (mod < 0) {
            /* Cached lighting shaders from an older build still work; only the newer extras are missing. */
            if (programs[0] && programs[1] && programs[2]) {
                const int only_optional = missing == optional;
                snprintf(s->status, sizeof(s->status), "%s", only_optional ? "1-pass (cached shaders)" :
                         "1-pass (cached; libshacccg.suprx needed for effects)");
                for (int i = 0; i < SHADER_COUNT; i++) *slots[i] = programs[i];
                return 0;
            }
            snprintf(s->status, sizeof(s->status), "2-pass: libshacccg.suprx not found (ur0:data/)");
            /* Keep independently usable cached particle shaders even without lighting. */
            for (int i = 0; i < SHADER_COUNT; i++) *slots[i] = programs[i];
            return -1;
        }
        sceShaccCgSetDefaultAllocator(shacc_malloc, free);
        sceIoMkdir("ux0:data/mn9vita", 0777);
        sceIoMkdir(CACHE_DIR, 0777);
        char extra_error[sizeof(s->status) - 20] = "";
        unsigned done = 0;
        if (report) report(user, done, missing);
        for (int i = 0; i < SHADER_COUNT; i++) {
            if (programs[i]) continue;
            /* Keep compiling independent groups; log failures of shaders with a fallback only to errors.txt. */
            programs[i] = compile(i, i >= TRINITY_XEL_INSTANCE_SHADER ? NULL : extra_error, sizeof(extra_error));
            if (report) report(user, ++done, missing);
        }
        sceShaccCgReleaseCompiler();
        if (extra_error[0]) snprintf(s->status, sizeof(s->status), "1-pass (failed: %s)", extra_error);
        else snprintf(s->status, sizeof(s->status), "1-pass (compiled, cached in " CACHE_DIR ")");
    } else {
        snprintf(s->status, sizeof(s->status), "1-pass (cached shaders)");
    }
    for (int i = 0; i < SHADER_COUNT; i++) *slots[i] = programs[i];
    return s->vertex && s->fragment && s->fragment_masked ? 0 : -1;
}

int lit_shaders_load(LitShaders *s) { return lit_shaders_load_with_progress(s, NULL, NULL); }
