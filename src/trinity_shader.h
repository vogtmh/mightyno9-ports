#ifndef MN9_TRINITY_SHADER_H
#define MN9_TRINITY_SHADER_H

/* Trinity's animated materials as one small program each. TRINITY_F (shaders_vita.c / shaders_gl.c) holds the same maths
   for every kind at once and stays as the fallback; tests/trinity_shader_gl_test.c compares the two.
   The scrolled coordinates come from trinity_skin_v, so the noise reads are not dependent. SOLID variants have no discard:
   they draw the triangles character_load sorted first (CharSection.solid), where every texel passes the cutoff. */
enum { TRINITY_FAST_BODY, TRINITY_FAST_PLAIN, TRINITY_FAST_FLAT, TRINITY_FAST_EYE, TRINITY_FAST_SPHERE,
       TRINITY_FAST_FOOT_INNER, TRINITY_FAST_FOOT_OUTER, TRINITY_FAST_KINDS };
#define TRINITY_SCROLLS 6
#define TRINITY_SOLID_KINDS ((1u << TRINITY_FAST_BODY) | (1u << TRINITY_FAST_PLAIN) | (1u << TRINITY_FAST_FLAT) | \
                             (1u << TRINITY_FAST_SPHERE))

/* UV velocity of vScroll0..5 per CHAR_TRINITY_* kind (1-based). */
static const float TRINITY_SCROLL[7][TRINITY_SCROLLS][2] = {
    [1] = {{-.02f, .18f}, {.03f, -.22f}, {0, .26f}, {.02f, .35f}, {-.03f, .20f}},
    [2] = {{-.02f, .18f}, {.03f, -.22f}, {0, .26f}},
    [3] = {{-.02f, .18f}, {.03f, -.22f}, {0, .26f}},
    [4] = {{-.01f, -.10f}, {.015f, -.15f}, {-.50f, -.20f}, {.015f, -.50f}},
    [5] = {{-.02f, .20f}, {.02f, .25f}, {0, .15f}, {.02f, .15f}, {-.02f, .10f}},
    [6] = {{-.02f, .20f}, {.02f, .25f}, {0, .15f}, {.02f, .15f}, {-.02f, .10f}, {0, .25f}},
};

/* Shared statements. The including file defines the language: SL_H/H2/H3/H4 (half types), SL_F2, SL_TEX, SL_MIX, SL_N(x)
   (a half literal) and SL_OUT(rgb). uTint.rgb already includes the damage colour; uTint.a scales the coverage. */
#define TRINITY_BODY_FIELD \
    "    " SL_H4 " m = " SL_TEX "(t0, vTexcoord);\n" \
    "    " SL_H " n = " SL_TEX "(t1, vScroll0).r + " SL_TEX "(t2, vScroll1).r;\n" \
    "    " SL_H " sub = " SL_TEX "(t3, vScroll2).r;\n" \
    "    " SL_H " field = m.a + m.b * (m.r + sub) * n;\n" \
    "    " SL_H " a = m.g + field;\n"
#define TRINITY_BODY_CUT "    if (max(m.r, a) * uTint.a < " SL_N(0.2) ") discard;\n"
#define TRINITY_BODY_RIM \
    "    " SL_H " d = sub * field * (" SL_TEX "(t3, vScroll3).r + " SL_TEX "(t3, vScroll4).r);\n" \
    "    a += m.g * d * d;\n"
#define TRINITY_BODY_GRADE "    " SL_H3 " color = " SL_TEX "(t4, " SL_F2 "(a, 0.5)).rgb * (" SL_N(1.5) " + m.b);\n"
#define TRINITY_BODY_SUB \
    "    " SL_H2 " sm = " SL_TEX "(t5, vTexcoord).rg;\n" \
    "    " SL_H3 " ramp = " SL_TEX "(t6, " SL_F2 "(sm.r + sm.g * n, 0.0)).rgb;\n" \
    "    color = " SL_MIX "(ramp, color, ramp.b);\n"
#define TRINITY_BODY_MAIN(CUT, RIM, SUB) TRINITY_BODY_FIELD CUT RIM TRINITY_BODY_GRADE SUB SL_OUT("color")

#define TRINITY_EYE_MAIN \
    TRINITY_BODY_FIELD \
    "    " SL_H " edge = " SL_N(1.0) " - vFacing;\n" \
    "    edge = edge * edge * edge; edge *= edge;\n" \
    "    if (max(" SL_N(1.5) " * m.r, a - " SL_N(2.0) " * edge) * uTint.a < " SL_N(0.2) ") discard;\n" \
    "    " SL_H3 " color = " SL_TEX "(t4, " SL_F2 "(a - edge, 0.0)).rgb;\n" /* clamped: every row index was <= 0 */ \
    SL_OUT("color")

#define TRINITY_SPHERE_CUT "    if (uTint.a * (m.b + f * (m.g + n)) < " SL_N(0.05) ") discard;\n"
#define TRINITY_SPHERE_MAIN(CUT) \
    "    " SL_H3 " m = " SL_TEX "(t0, vTexcoord).rgb;\n" \
    "    " SL_H " n = " SL_TEX "(t1, vScroll0).r + " SL_TEX "(t2, vScroll1).r;\n" \
    "    " SL_H " edge = " SL_N(1.0) " - vFacing;\n" \
    "    " SL_H " f = " SL_N(1.0) " - edge * edge * edge;\n" \
    "    " SL_H " f2 = f * f, f4 = f2 * f2;\n" \
    "    f = f4 * f4 * f2;\n" \
    CUT \
    "    " SL_H3 " color = " SL_TEX "(t3, clamp(" SL_F2 "(f * (m.r * n + m.g) * m.r, m.r), 0.0, 1.0)).rgb +\n" \
    "        m.r * " SL_H3 "(" SL_N(1.0) ", " SL_N(0.05) ", " SL_N(0.1) ") * " SL_TEX "(t4, vScroll2).rgb * " SL_TEX "(t5, vScroll3).rgb;\n" \
    SL_OUT("color")

#define TRINITY_FOOT_GLOSS "    grade += pan * " SL_TEX "(t2, vScroll5).rgb;\n"
#define TRINITY_FOOT_MAIN(GLOSS) \
    "    " SL_H4 " m = " SL_TEX "(t0, vTexcoord);\n" \
    "    " SL_H " edge = " SL_N(1.0) " - vFacing;\n" \
    "    edge = edge * edge * edge; edge *= edge;\n" \
    "    " SL_H " n = " SL_TEX "(t3, vScroll0).r + " SL_TEX "(t1, vScroll1).a;\n" \
    "    " SL_H " a = m.g + m.a + m.b * (m.r + " SL_TEX "(t1, vScroll2).b) * n - edge;\n" \
    "    " SL_H " pan = " SL_TEX "(t1, vScroll3).r + " SL_TEX "(t1, vScroll4).g;\n" \
    "    " SL_H2 " sm = " SL_TEX "(t5, vTexcoord).rg;\n" \
    "    " SL_H3 " ramp = " SL_TEX "(t6, " SL_F2 "(sm.r + sm.g * pan, 0.0)).rgb;\n" \
    "    if (max(" SL_N(1.5) " * m.r, a - edge) * ramp.r * uTint.a < " SL_N(0.2) ") discard;\n" \
    "    " SL_H3 " grade = " SL_TEX "(t4, " SL_F2 "(a, vFacing)).rgb;\n" \
    GLOSS \
    "    " SL_H3 " color = " SL_MIX "(ramp, grade, ramp.b);\n" \
    SL_OUT("color")

/* Shader table order: the masked program of every kind, then the solid ones. X(slot name, source name, statements) */
#define TRINITY_FAST_LIST(X) \
    X(trinity_body, TRINITY_BODY_MAIN(TRINITY_BODY_CUT, TRINITY_BODY_RIM, TRINITY_BODY_SUB)) \
    X(trinity_plain, TRINITY_BODY_MAIN(TRINITY_BODY_CUT, TRINITY_BODY_RIM, "")) \
    X(trinity_flat, TRINITY_BODY_MAIN(TRINITY_BODY_CUT, "", "")) \
    X(trinity_eye, TRINITY_EYE_MAIN) \
    X(trinity_sphere, TRINITY_SPHERE_MAIN(TRINITY_SPHERE_CUT)) \
    X(trinity_foot_inner, TRINITY_FOOT_MAIN("")) \
    X(trinity_foot_outer, TRINITY_FOOT_MAIN(TRINITY_FOOT_GLOSS)) \
    X(trinity_body_solid, TRINITY_BODY_MAIN("", TRINITY_BODY_RIM, TRINITY_BODY_SUB)) \
    X(trinity_plain_solid, TRINITY_BODY_MAIN("", TRINITY_BODY_RIM, "")) \
    X(trinity_flat_solid, TRINITY_BODY_MAIN("", "", "")) \
    X(trinity_sphere_solid, TRINITY_SPHERE_MAIN(""))
#define TRINITY_FAST_PROGRAMS 11

/* Index of a kind's solid program in the list; only for TRINITY_SOLID_KINDS. */
static inline int trinity_solid_program(int fast) {
    return TRINITY_FAST_KINDS + (fast == TRINITY_FAST_SPHERE ? 3 : fast);
}

#endif
