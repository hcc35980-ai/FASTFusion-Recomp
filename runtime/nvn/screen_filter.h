// Screen filter (Cosmetics tab "Screen filter"), live: applied in the present pass, after the upscaler, to the whole
// game image - the game's own HUD included (the original's look), our overlay menus not. The image is gamma-encoded
// there. Shared by the Metal (metal.m present_src) and Vulkan (vulkan/shaders.c present.frag) present shaders: `c` is
// the colour (float3 / vec3), pf.x the mode.
//   1 Game Boy: the original's four greens (#0F380F #306230 #8BAC0F #9BBC0F), chosen by luminance
//   2 Game Boy Color: more saturated and a little brighter, 6 levels a channel (its 15-bit colours, posterised)
//   3 Grayscale: luminance only, no tint, contrast raised a little (a gentle S-curve)
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include "../settings.h"

enum { SCREEN_FILTER_OFF, SCREEN_FILTER_GB, SCREEN_FILTER_GBC, SCREEN_FILTER_GRAY };

// pf for the present shader (x: the mode)
static inline void screen_filter_params(float pf[4]) {
    pf[0] = (float)g_settings.screen_filter;
    pf[1] = pf[2] = pf[3] = 0;
}

// Colour profile (FAST: the start screen's Display page), in the same pass and place: brightness, contrast, gamma,
// saturation and a warm / cool balance of the finished, gamma-encoded picture. The game's own rendering is untouched.
// pg = (brightness, contrast, gamma, saturation) as factors, pf.y = warmth (-1 cool .. 1 warm); pg.z == 0: off.
//   Vivid: richer colours.  Racing: punchy contrast, cool whites.  Realistic: natural, slightly muted and warm.
//   Cinematic: deeper shadows, warm, a little desaturated.  The player's three sliders multiply the profile's values.
enum { COLOUR_PROFILE_DEFAULT, COLOUR_PROFILE_VIVID, COLOUR_PROFILE_RACING, COLOUR_PROFILE_REALISTIC, COLOUR_PROFILE_CINEMATIC,
       N_COLOUR_PROFILES };
static inline void colour_grade_params(float pf[4], float pg[4]) {
    //                                            bright contrast gamma  sat    warmth
    static const float k[N_COLOUR_PROFILES][5] = {{1.00f, 1.00f, 1.00f, 1.00f, 0.00f},
                                                  {1.02f, 1.08f, 1.00f, 1.30f, 0.00f},
                                                  {1.03f, 1.16f, 0.96f, 1.15f, -0.35f},
                                                  {1.00f, 1.03f, 1.03f, 0.88f, 0.25f},
                                                  {0.98f, 1.12f, 0.92f, 0.92f, 0.50f}};
    static int env = -1, ev[4];  // (tests: LARECOMP_COLOUR=profile,brightness,gamma,saturation instead of the settings)
    if (env < 0) {
        const char *e = getenv("LARECOMP_COLOUR");
        env = e && sscanf(e, "%d,%d,%d,%d", &ev[0], &ev[1], &ev[2], &ev[3]) == 4;
    }
    if (env) g_settings.colour_profile = ev[0], g_settings.colour_brightness = ev[1], g_settings.colour_gamma = ev[2], g_settings.colour_saturation = ev[3];
    int p = g_settings.colour_profile >= 0 && g_settings.colour_profile < N_COLOUR_PROFILES ? g_settings.colour_profile : 0;
    // FAST Fusion's Default: a little richer than the game's own output, which looks pale on a PC monitor next to the
    // console footage (start line: midtones ~10% brighter, sky and ship blues weaker) - user 2026-12-09, "5-10%"
    static const float fusion_default[5] = {1.00f, 1.05f, 0.95f, 1.10f, 0.00f};
    extern bool game_is_fusion(void);
    static int fus = -1;
    if (fus < 0) fus = game_is_fusion();
    const float *kp = fus && p == 0 ? fusion_default : k[p];
    pg[0] = kp[0] * (float)g_settings.colour_brightness / 100.0f;
    pg[1] = kp[1];
    pg[2] = kp[2] * (float)g_settings.colour_gamma / 100.0f;
    pg[3] = kp[3] * (float)g_settings.colour_saturation / 100.0f;
    pf[1] = kp[4];
    if (p == 0 && !fus && g_settings.colour_brightness == 100 && g_settings.colour_gamma == 100 && g_settings.colour_saturation == 100)
        pg[2] = 0;  // (nothing to do: the shader skips it)
}
#define COLOUR_GRADE_SRC                                                                                               \
    "  if (pg.z > 0.0) {\n"                                                                                          \
    "    c = pow(clamp(c, 0.0, 1.0), vec3(1.0 / pg.z));\n"                                                           \
    "    c = (c - 0.5) * pg.y + 0.5;\n"                                                                              \
    "    c *= pg.x * vec3(1.0 + 0.06 * pf.y, 1.0, 1.0 - 0.06 * pf.y);\n"                                             \
    "    c = clamp(mix(vec3(dot(c, vec3(0.299, 0.587, 0.114))), c, pg.w), 0.0, 1.0);\n"                              \
    "  }\n"

#define SCREEN_FILTER_SRC(V3)                                                                                          \
    "  if (pf.x > 0.5) {\n"                                                                                            \
    "    float l = dot(c, " V3 "(0.299, 0.587, 0.114));\n"                                                             \
    "    if (pf.x < 1.5) {\n"                                                                                          \
    "      float q = clamp((l - 0.06) / 0.66, 0.0, 0.999) * 4.0;\n"                                                    \
    "      c = q < 1.0 ? " V3 "(0.059, 0.220, 0.059) : q < 2.0 ? " V3 "(0.188, 0.384, 0.188) :\n"                      \
    "          q < 3.0 ? " V3 "(0.545, 0.675, 0.059) : " V3 "(0.608, 0.737, 0.059);\n"                                 \
    "    } else if (pf.x < 2.5) {\n"                                                                                   \
    "      c = clamp(mix(" V3 "(l), c, 1.4) * 1.06, 0.0, 1.0);\n"                                                      \
    "      c = floor(c * 5.0 + 0.5) / 5.0;\n"                                                                          \
    "    } else {\n"                                                                                                   \
    "      l = clamp((l - 0.5) * 1.2 + 0.5, 0.0, 1.0);\n"                                                              \
    "      c = " V3 "(l * l * (3.0 - 2.0 * l) * 0.35 + l * 0.65);\n"                                                   \
    "    }\n"                                                                                                          \
    "  }\n"
