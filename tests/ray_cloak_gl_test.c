/* Offscreen macOS regression for Ray's cloak, flash and Xel cutouts. */
#define GL_SILENCE_DEPRECATION
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl3.h>
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "../src/particles.h"
#include "../src/shaders_vita.h"

extern const SceGxmProgram texture_v_gxp_start;

static GLuint compile(GLenum stage, const SceGxmProgram *program) {
    const char *prefix = stage == GL_VERTEX_SHADER ?
        "#version 330 core\nuniform float uFlipY;\n"
        "#define FINISH gl_Position = vec4(gl_Position.x, gl_Position.y * uFlipY, 2.0 * gl_Position.z - gl_Position.w, gl_Position.w)\n" :
        "#version 330 core\nout vec4 fragColor;\n#define saturate(x) clamp((x), 0.0, 1.0)\n";
    GLuint shader = glCreateShader(stage);
    glShaderSource(shader, 2, (const char *[]){prefix, program->source}, NULL);
    glCompileShader(shader);
    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        fprintf(stderr, "%s: %s\n", program->name, log);
        exit(1);
    }
    return shader;
}

static GLuint link(GLuint vertex, GLuint fragment) {
    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    GLint ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(program, sizeof(log), NULL, log);
        fprintf(stderr, "%s\n", log);
        exit(1);
    }
    return program;
}

static void check_flash(const LitShaders *shaders) {
    const GLuint v = compile(GL_VERTEX_SHADER, shaders->flame_vertex);
    const GLuint f = compile(GL_FRAGMENT_SHADER, shaders->ray_cloak_flash_fragment);
    const GLuint program = link(v, f);
    glUseProgram(program);
    glUniform1f(glGetUniformLocation(program, "uFlipY"), 1.0f);
    glUniformMatrix4fv(glGetUniformLocation(program, "wvp"), 1, GL_FALSE,
                       (const float[16]){1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
    glUniform1i(glGetUniformLocation(program, "t0"), 0);
    const GLint scroll = glGetUniformLocation(program, "uCloakScroll");
    assert(scroll >= 0);

    GLuint vao, texture;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    const GLint pos = glGetAttribLocation(program, "aPosition");
    glEnableVertexAttribArray(pos);
    glVertexAttribPointer(pos, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glVertexAttrib2f(glGetAttribLocation(program, "aTexcoord"), 0.28f, 0.12f);
    glVertexAttrib4f(glGetAttribLocation(program, "aColor"), 0.0875f, 0.0875f, 0.0875f, 0.35f);
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    uint8_t mask[16];
    for (int i = 0; i < 16; i++) mask[i] = 16 + 14 * i;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 4, 4, 0, GL_RED, GL_UNSIGNED_BYTE, mask);
    glDisable(GL_BLEND);
    for (int i = 0; i < 2; i++) {
        float offsets[4];
        fx_ray_cloak_flash_offsets(1.25f * i, offsets);
        glUniform4fv(scroll, 1, offsets);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        uint8_t pixel[4];
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        /* At 1.25 s the first lookup wraps on U, and the second on V. */
        const int expected = (int)lroundf(0.35f * (i ? mask[3] * mask[13] : mask[1] * mask[1]) / 255.0f);
        for (int k = 0; k < 4; k++) assert(abs(pixel[k] - expected) <= 1);
        assert(glGetError() == GL_NO_ERROR);
    }
}

static void check_xel(const LitShaders *shaders, GLuint vbo, GLuint fbo) {
    const GLuint f = compile(GL_FRAGMENT_SHADER, shaders->ray_helmet_fragment);
    const GLuint skin = compile(GL_VERTEX_SHADER, shaders->char_skin_vertex);
    glDeleteProgram(link(skin, f));
    glDeleteShader(skin);
    const GLuint v = compile(GL_VERTEX_SHADER, &texture_v_gxp_start);
    const GLuint program = link(v, f);
    glDeleteShader(v);
    glDeleteShader(f);
    glUseProgram(program);
    glUniform1f(glGetUniformLocation(program, "uFlipY"), 1.0f);
    glUniformMatrix4fv(glGetUniformLocation(program, "wvp"), 1, GL_FALSE,
                       (const float[16]){1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
    const GLint params = glGetUniformLocation(program, "uXelParams");
    const GLint tint = glGetUniformLocation(program, "uXelTint");
    assert(params >= 0 && tint >= 0);

    GLuint vao, depth_buffer, textures[3];
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const GLint pos = glGetAttribLocation(program, "aPosition");
    const GLint uv = glGetAttribLocation(program, "aTexcoord");
    assert(pos >= 0 && uv >= 0);
    glEnableVertexAttribArray(pos);
    glVertexAttribPointer(pos, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glVertexAttrib2f(uv, 0.30f, 0.135f);

    /* At t=6, the cape taps G at (2,2), B at (1,2), and R at (3,0).
       The helmet keeps the flow tap but its scaled UVs see only B at (3,3). */
    const uint8_t noise[4][8][4] = {
        [0][3] = {128, 0, 0, 0},
        [2][1] = {0, 0, 128, 0},
        [2][2] = {0, 192, 0, 0},
        [3][3] = {0, 0, 128, 0},
    };
    const uint8_t muff[] = {16, 8, 128, 16}, grade[] = {36, 100, 144, 255};
    const struct { const char *sampler; int width, height; const void *pixels; } inputs[] = {
        {"t0", 8, 4, noise}, {"t1", 1, 1, muff}, {"t2", 1, 1, grade},
    };
    glGenTextures(3, textures);
    for (int i = 0; i < 3; i++) {
        const GLint location = glGetUniformLocation(program, inputs[i].sampler);
        assert(location >= 0);
        glUniform1i(location, i);
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, i == 0 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, i == 0 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, inputs[i].width, inputs[i].height, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, inputs[i].pixels);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenRenderbuffers(1, &depth_buffer);
    glBindRenderbuffer(GL_RENDERBUFFER, depth_buffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 1, 1);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_buffer);
    assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glClearDepth(1.0);
    glClearColor(1, 1, 1, 1);

    /* The cape mask rises from ~.094 to ~.505 (tinted coverage ~.207 vs ~.192 at t=6).
       Scaled helmet noise reaches ~.300, so it only passes at full tint alpha here. */
    const struct { float time, scale, alpha; int kept; } cases[] = {
        {0, 1, 0.41f, 0}, {6, 1, 0.41f, 1}, {6, 1, 0.38f, 0},
        {0, 2, 1.00f, 0}, {6, 2, 0.41f, 0}, {6, 2, 1.00f, 1},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
        glUniform4f(tint, 1, 1, 1, cases[i].alpha);
        for (int depth_only = 0; depth_only < 2; depth_only++) {
            glUniform3f(params, cases[i].time, cases[i].scale, (float)depth_only);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            uint8_t pixel[4] = {0};
            float depth = -1.0f;
            glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            glReadPixels(0, 0, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);

            int color_ok = 1;
            if (!cases[i].kept || depth_only) {
                /* A discard leaves the white clear value; a kept depth-only fragment writes zero. */
                const int expected = cases[i].kept ? 0 : 255;
                for (int k = 0; k < 4; k++) color_ok &= pixel[k] == expected;
            } else {
                const float lin_scale = (cases[i].scale == 1 ? 1.0f : 0.3f) + muff[2] / 255.0f;
                for (int k = 0; k < 3; k++) {
                    const int expected = (int)lroundf(255.0f * sqrtf(grade[k] / 255.0f * lin_scale));
                    color_ok &= abs(pixel[k] - expected) <= 1;
                }
            }
            const float expected_depth = cases[i].kept ? 0.5f : 1.0f;
            const GLenum error = glGetError();
            if (!color_ok || !(fabsf(depth - expected_depth) <= 1e-6f) || error != GL_NO_ERROR) {
                fprintf(stderr, "Ray Xel t=%g scale=%g alpha=%g depth-only=%d: RGBA=(%u,%u,%u,%u), "
                                "depth=%g (expected %g), GL error=0x%x\n",
                        cases[i].time, cases[i].scale, cases[i].alpha, depth_only,
                        (unsigned)pixel[0], (unsigned)pixel[1], (unsigned)pixel[2], (unsigned)pixel[3],
                        depth, expected_depth, error);
                exit(1);
            }
        }
    }
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, 0);
    glDeleteRenderbuffers(1, &depth_buffer);
    glDeleteTextures(3, textures);
    glDeleteVertexArrays(1, &vao);
    glUseProgram(0);
    glDeleteProgram(program);
}

static void check_trinity(const LitShaders *shaders, GLuint vbo, GLuint fbo) {
    GLuint frag = compile(GL_FRAGMENT_SHADER, shaders->trinity_fragment);
    GLuint gpu = link(compile(GL_VERTEX_SHADER, shaders->char_skin_vertex), frag);
    glDeleteProgram(gpu);
    GLuint program = link(compile(GL_VERTEX_SHADER, shaders->vertex), frag);
    glUseProgram(program);
    glUniform1f(glGetUniformLocation(program, "uFlipY"), 1);
    glUniformMatrix4fv(glGetUniformLocation(program, "wvp"), 1, GL_FALSE,
                       (const float[16]){1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
    glUniform4f(glGetUniformLocation(program, "uTrinityTint"), 1, 1, 1, 1);
    GLint param = glGetUniformLocation(program, "uTrinity");
    assert(param >= 0);
    GLuint vao, textures[7], depth_buffer;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    GLuint pos = glGetAttribLocation(program, "aPosition");
    glEnableVertexAttribArray(pos);
    glVertexAttribPointer(pos, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glVertexAttrib2f(glGetAttribLocation(program, "aTexcoord"), .2f, .2f);
    const GLuint view = glGetAttribLocation(program, "aLightcoord");
    const uint8_t input[7][8] = {
        {0, 0, 255, 18}, {0, 0, 0, 255, 255, 0, 0, 255}, {0, 0, 0, 255},
        {255, 0, 0, 255}, {64, 0, 16, 255}, {255, 0, 0, 0}, {0, 0, 255, 255},
    };
    glGenTextures(7, textures);
    for (int i = 0; i < 7; i++) {
        char name[8];
        snprintf(name, sizeof(name), "t%d", i);
        assert(glGetUniformLocation(program, name) >= 0);
        glUniform1i(glGetUniformLocation(program, name), i);
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, i == 1 ? 2 : 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, input[i]);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenRenderbuffers(1, &depth_buffer);
    glBindRenderbuffer(GL_RENDERBUFFER, depth_buffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 1, 1);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_buffer);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0, 1, 0, 1);
    const struct { float kind, time, view; int keep; } cases[] = {
        {1, 0, .984375f, 0}, {1, 30, .984375f, 1},
        {2, 30, .984375f, 1}, {2, 30, .015625f, 0},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); i++) for (int depth = 0; depth < 2; depth++) {
        glVertexAttrib2f(view, .5f, cases[i].view);
        glUniform4f(param, cases[i].time, cases[i].kind, 1, depth);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        uint8_t rgba[4];
        float z;
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glReadPixels(0, 0, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &z);
        assert(fabsf(z - (cases[i].keep ? .5f : 1)) < .000001f);
        if (!cases[i].keep) assert(rgba[1] == 255);
        else if (depth) assert(!rgba[0] && !rgba[1] && !rgba[2]);
        else assert(rgba[0] >= 126 && !rgba[1] && rgba[2] >= 62);
        assert(glGetError() == GL_NO_ERROR);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textures[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 (const uint8_t[]){0, 255, 0, 255});
    for (int face = 0; face < 2; face++) for (int depth = 0; depth < 2; depth++) {
        glVertexAttrib2f(view, .5f, face ? .984375f : .015625f);
        glUniform4f(param, 0, 4, 1, depth);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        uint8_t rgba[4];
        float z;
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glReadPixels(0, 0, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &z);
        assert(fabsf(z - (face ? .5f : 1)) < .000001f);
        if (!face) assert(rgba[1] == 255);
        else if (depth) assert(!rgba[0] && !rgba[1] && !rgba[2]);
        else assert(rgba[0] == 255 && !rgba[1] && !rgba[2]);
        assert(glGetError() == GL_NO_ERROR);
    }
    /* Both foot layers must leave the same holes in depth and colour. Only the outer one has gloss. */
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, textures[1]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 (const uint8_t[]){128, 0, 0, 0});
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, textures[2]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 (const uint8_t[]){0, 128, 0, 255});
    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, textures[6]);
    for (int layer = 5; layer <= 6; layer++) for (int depth = 0; depth < 2; depth++) {
        for (int sample = 0; sample < 3; sample++) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         (const uint8_t[]){sample == 0 ? 0 : 255, 0, 255, 255});
            glVertexAttrib2f(view, .5f, sample == 1 ? .015625f : .984375f);
            glUniform4f(param, 0, layer, 1, depth);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            uint8_t rgba[4];
            float z;
            glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
            glReadPixels(0, 0, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &z);
            assert(fabsf(z - (sample == 2 ? .5f : 1)) < .000001f);
            if (sample != 2) assert(rgba[1] == 255);
            else if (depth) assert(!rgba[0] && !rgba[1] && !rgba[2]);
            else {
                assert(abs(rgba[0] - 128) <= 1 && abs(rgba[2] - 64) <= 1);
                assert(abs(rgba[1] - (layer == 6 ? 128 : 0)) <= 1);
            }
            assert(glGetError() == GL_NO_ERROR);
        }
    }
    glActiveTexture(GL_TEXTURE0);
    glDeleteRenderbuffers(1, &depth_buffer);
    glDeleteTextures(7, textures);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
    puts("Trinity: CPU/GPU links, scrolling mask, eye and Wurm view angles, and shared depth cutouts passed");
}

static void check_trinity_xel(const LitShaders *shaders, GLuint vbo, GLuint fbo) {
    GLuint program = link(compile(GL_VERTEX_SHADER, shaders->flame_vertex),
                          compile(GL_FRAGMENT_SHADER, shaders->trinity_xel_fragment));
    glUseProgram(program);
    glUniform1f(glGetUniformLocation(program, "uFlipY"), 1);
    glUniformMatrix4fv(glGetUniformLocation(program, "wvp"), 1, GL_FALSE,
                       (const float[16]){1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const GLuint pos = glGetAttribLocation(program, "aPosition");
    glEnableVertexAttribArray(pos);
    glVertexAttribPointer(pos, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glVertexAttrib2f(glGetAttribLocation(program, "aTexcoord"), 1, .2f);
    const GLuint color = glGetAttribLocation(program, "aColor"), eye = glGetAttribLocation(program, "aColor2");
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glClearColor(0, 1, 0, 1);
    const struct { float cosine, alpha; } cases[] = {{1, .32f}, {1, .34f}, {.5f, 1}, {0, 0}};
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
        const float cosine = cases[i].cosine;
        glVertexAttrib4f(color, .2f, .0225f, .16f, cases[i].alpha);
        glVertexAttrib4f(eye, .5f + .5f * sqrtf(1 - cosine * cosine), .5f, .5f + .5f * cosine, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        uint8_t rgba[4];
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        const float rim = powf(1 - cosine, 4);
        if (cases[i].alpha + (1 - cases[i].alpha) * rim < .3333f) assert(rgba[0] == 0 && rgba[1] == 255);
        else {
            const float core[3] = {.8f, .09f, .64f}, edge[3] = {1, .2f, 0};
            for (int k = 0; k < 3; k++)
                assert(abs(rgba[k] - (int)lroundf(255 * sqrtf(core[k] + (edge[k] - core[k]) * rim))) <= 1);
        }
        assert(glGetError() == GL_NO_ERROR);
    }
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
    puts("Trinity xel: untextured pink output, fourth-power rim and masked cutoff passed");
}

static void check_ground_ice(const LitShaders *shaders, GLuint vbo) {
    const GLuint v = compile(GL_VERTEX_SHADER, shaders->flame_vertex);
    const GLuint f = compile(GL_FRAGMENT_SHADER, shaders->ray_ice_fragment);
    const GLuint program = link(v, f);
    glDeleteShader(v);
    glDeleteShader(f);
    glUseProgram(program);
    glUniform1f(glGetUniformLocation(program, "uFlipY"), 1.0f);
    glUniformMatrix4fv(glGetUniformLocation(program, "wvp"), 1, GL_FALSE,
                       (const float[16]){1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
    glUniform1i(glGetUniformLocation(program, "t0"), 0);

    GLuint vao, texture;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const GLuint pos = glGetAttribLocation(program, "aPosition");
    const GLuint color = glGetAttribLocation(program, "aColor"), eye = glGetAttribLocation(program, "aColor2");
    glEnableVertexAttribArray(pos);
    glVertexAttribPointer(pos, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glVertexAttrib2f(glGetAttribLocation(program, "aTexcoord"), .5f, .5f);
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    const uint8_t texel[4] = {48, 64, 80, 128}; /* Premultiplied like the exported eff_ice. */
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, texel);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    const int background = 32, alpha = 96;
    const float core[3] = {.1f, .5f, 1}, rim[3] = {.2f, .6f, 2};
    glClearColor(background / 255.0f, background / 255.0f, background / 255.0f, alpha / 255.0f);
    for (int i = 0; i < 4; i++) {
        const float cosine = 1 - .5f * i, opacity = i == 3 ? 0 : .5f;
        glVertexAttrib4f(color, core[0] * opacity / 4, core[1] * opacity / 4, core[2] * opacity / 4, opacity);
        glVertexAttrib4f(eye, .5f + .5f * sqrtf(1 - cosine * cosine), .5f, .5f + .5f * cosine, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        uint8_t rgba[4];
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        const float edge = powf(1 - fmaxf(cosine, 0), 4);
        for (int k = 0; k < 3; k++) {
            const float tint = core[k] + (rim[k] - core[k]) * edge;
            const int expected = background + (int)lroundf(texel[k] * powf(tint, 1.0f / 2.2f) * 1.4f * opacity);
            assert(abs(rgba[k] - expected) <= 1);
        }
        assert(rgba[3] == alpha && glGetError() == GL_NO_ERROR);
    }
    glDeleteTextures(1, &texture);
    glDeleteVertexArrays(1, &vao);
    glUseProgram(0);
    glDeleteProgram(program);
    puts("Cryosphere grounded ice: fourth-power additive rim and alpha preservation passed");
}

int main(void) {
    CGLPixelFormatObj format;
    CGLContextObj context;
    GLint count;
    const CGLPixelFormatAttribute attrs[] = {kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute)kCGLOGLPVersion_GL4_Core, 0};
    assert(CGLChoosePixelFormat(attrs, &format, &count) == kCGLNoError && format);
    assert(CGLCreateContext(format, NULL, &context) == kCGLNoError);
    CGLReleasePixelFormat(format);
    assert(CGLSetCurrentContext(context) == kCGLNoError);

    LitShaders shaders;
    assert(!lit_shaders_load(&shaders));
    GLuint frag = compile(GL_FRAGMENT_SHADER, shaders.ray_cloak_fragment);
    GLuint skinned = link(compile(GL_VERTEX_SHADER, shaders.char_skin_vertex), frag);
    glDeleteProgram(skinned);
    GLuint program = link(compile(GL_VERTEX_SHADER, shaders.vertex), frag);
    glUseProgram(program);
    glUniform1f(glGetUniformLocation(program, "uFlipY"), 1.0f);
    glUniformMatrix4fv(glGetUniformLocation(program, "wvp"), 1, GL_FALSE,
                       (const float[16]){1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
    glUniform1i(glGetUniformLocation(program, "t0"), 0);
    glUniform1i(glGetUniformLocation(program, "t1"), 1);
    glUniform4f(glGetUniformLocation(program, "uCloakTint"), 1, 1, 1, 0.5f);
    const GLint rim = glGetUniformLocation(program, "uCloakRim");
    assert(rim >= 0);

    GLuint vao, vbo, fbo, textures[3];
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const float triangle[] = {-1, -1, 0.5f, 3, -1, 0.5f, -1, 3, 0.5f};
    glBufferData(GL_ARRAY_BUFFER, sizeof(triangle), triangle, GL_STATIC_DRAW);
    const GLint pos = glGetAttribLocation(program, "aPosition");
    assert(pos >= 0);
    glEnableVertexAttribArray(pos);
    glVertexAttribPointer(pos, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glVertexAttrib2f(glGetAttribLocation(program, "aTexcoord"), 0.5f, 0.5f);
    glVertexAttrib2f(glGetAttribLocation(program, "aLightcoord"), 0.5f, 0.5f);

    glGenTextures(3, textures);
    for (int i = 0; i < 3; i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    }
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textures[2], 0);
    assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    glViewport(0, 0, 1, 1);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glDisable(GL_DITHER);

    const uint8_t base = 192, scene = 149, emission = 71;
    const struct { uint8_t alpha, lut_rgb, lut_alpha; float cutoff, rim, mix; } cases[] = {
        {127,   0,   0,  0.5f, 0, 0},             /* tooth cutout */
        {128,   0,   0,  0.5f, 0, 0.5f},          /* tooth just inside: alpha is a test, not a multiplier */
        {192, 255, 255,  0.5f, 0, 0.5f},          /* no LUT lighting on RayMant1 */
        {128, 255, 255, -1.0f, 0, 64.0f / 255},  /* translucent neck coverage */
        {255,   0, 255,  0.5f, 0.1f, 0.5f},       /* RayBase rim without diffuse light */
        {255, 255, 255,  0.5f, 0.1f, 0.5f},       /* changing LUT diffuse must not change cloak */
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
        const uint8_t l = cases[i].lut_rgb;
        glActiveTexture(GL_TEXTURE0);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                        (const uint8_t[]){base, base, base, cases[i].alpha});
        glActiveTexture(GL_TEXTURE1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                        (const uint8_t[]){l, l, l, cases[i].lut_alpha});
        glUniform4f(rim, cases[i].rim, cases[i].rim, cases[i].rim, cases[i].cutoff);
        glClearColor(scene / 255.0f, scene / 255.0f, scene / 255.0f, emission / 255.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        uint8_t pixel[4];
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        const float c = base / 255.0f;
        const float fg = 255.0f * sqrtf(0.125f * c * c + cases[i].lut_alpha / 255.0f * cases[i].rim * sqrtf(c));
        const int expected = (int)lroundf(scene + cases[i].mix * (fg - scene));
        for (int k = 0; k < 3; k++) assert(abs(pixel[k] - expected) <= 1);
        assert(pixel[3] == emission);
        assert(glGetError() == GL_NO_ERROR);
    }
    check_flash(&shaders);
    check_xel(&shaders, vbo, fbo);
    check_trinity(&shaders, vbo, fbo);
    check_trinity_xel(&shaders, vbo, fbo);
    check_ground_ice(&shaders, vbo);
    CGLSetCurrentContext(NULL);
    CGLReleaseContext(context);
    puts("Ray cloak: CPU/GPU links, tooth cutoff, neck coverage, rim, preserved scene alpha and scrolling mask passed");
    puts("Ray Xel: CPU/GPU links, cape and helmet cutoff, matching depth coverage and grade color passed");
    return 0;
}
