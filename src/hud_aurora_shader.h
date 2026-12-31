#ifndef MN9_HUD_AURORA_SHADER_H
#define MN9_HUD_AURORA_SHADER_H

/* Shared Cg / GLSL material from the approved Aurora Current preview. Output is screen-blended RGB. */
#define HUD_AURORA_SHADER \
    "float aurora_hash(float2 p) {\n" \
    "    p = frac(p * float2(123.34, 345.45));\n" \
    "    p += dot(p, p + 34.345);\n" \
    "    return frac(p.x * p.y);\n" \
    "}\n" \
    "float aurora_noise(float2 p) {\n" \
    "    float2 i = floor(p), f = frac(p);\n" \
    "    f = f * f * (3.0 - 2.0 * f);\n" \
    "    return lerp(lerp(aurora_hash(i), aurora_hash(i + float2(1.0, 0.0)), f.x),\n" \
    "                lerp(aurora_hash(i + float2(0.0, 1.0)), aurora_hash(i + float2(1.0, 1.0)), f.x), f.y);\n" \
    "}\n" \
    "float aurora_fbm(float2 p) {\n" \
    "    float sum = 0.0, weight = 0.5;\n" \
    "    for (int i = 0; i < 4; i++) {\n" \
    "        sum += weight * aurora_noise(p);\n" \
    "        p = float2(1.6 * p.x - 1.2 * p.y, 1.2 * p.x + 1.6 * p.y) + 7.13;\n" \
    "        weight *= 0.5;\n" \
    "    }\n" \
    "    return sum;\n" \
    "}\n" \
    "float3 hud_aurora(float2 uv, float clock, float level) {\n" \
    "    float t = clock * (0.18 + level * 0.24), gain = 0.24 + level * 0.34;\n" \
    "    float body = 0.0, hot = 0.0;\n" \
    "    for (int i = 0; i < 3; i++) {\n" \
    "        float phase = float(i) * 2.1;\n" \
    "        float fold = 0.5 + 0.15 * sin(uv.x * 9.0 + t + phase)\n" \
    "            + (aurora_fbm(float2(uv.x * 6.0 + phase, t * 0.45)) - 0.5) * (0.2 + level * 0.12);\n" \
    "        float distance = abs(uv.y - fold);\n" \
    "        float ribbon = exp(-distance / (0.025 + level * 0.012));\n" \
    "        float halo = exp(-distance / 0.15);\n" \
    "        body += ribbon * 0.6 + halo * 0.12;\n" \
    "        hot += ribbon * 0.4;\n" \
    "    }\n" \
    "    float edge = smoothstep(0.0, 0.1, uv.y) * smoothstep(0.0, 0.1, 1.0 - uv.y);\n" \
    "    float3 tint = level < 0.5 ? float3(0.0, 215.0 / 255.0, 1.0)\n" \
    "        : level < 1.5 ? float3(200.0 / 255.0, 90.0 / 255.0, 1.0)\n" \
    "        : float3(1.0, 190.0 / 255.0, 30.0 / 255.0);\n" \
    "    float3 colour = lerp(tint, float3(1.0, 0.99, 0.93), clamp(hot, 0.0, 0.95));\n" \
    "    return colour * (clamp(body * gain, 0.0, 0.85) * edge);\n" \
    "}\n"

#define HUD_AURORA_GLSL \
    "#define float2 vec2\n#define float3 vec3\n#define lerp mix\n#define frac fract\n" \
    HUD_AURORA_SHADER

#endif
