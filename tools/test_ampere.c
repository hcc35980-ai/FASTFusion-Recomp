// Offline check of the Switch 2 shader decoder (runtime/nvn/maxwell/ampere.inc): translates every shader of a dump
// folder (LARECOMP_DUMP_SHADERS: <n>_vs.bin / <n>_fs.bin + <n>_ctrl.bin, a vertex shader followed by its fragment
// shader) to Vulkan GLSL and compiles it with shaderc. Prints what fails and why; -o <dir> keeps the GLSL.
//   clang -O1 -Iruntime/nvn/maxwell -o build/test_ampere.exe tools/test_ampere.c runtime/nvn/maxwell/translate.c -lshaderc_shared
//   build/test_ampere.exe <dump folder> [-o <out folder>] [-q]
#include <shaderc/shaderc.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shader.h"


static uint8_t *load(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *n = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = calloc(1, *n + 64);
    if (fread(b, 1, *n, f) != *n) { free(b); b = NULL; }
    fclose(f);
    return b;
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".", *out = NULL;
    bool quiet = false;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "-q")) quiet = true;
    }
    maxwell_glsl_quad_deriv = true;
    shaderc_compiler_t comp = shaderc_compiler_initialize();
    shaderc_compile_options_t opt = shaderc_compile_options_initialize();
    shaderc_compile_options_set_target_env(opt, shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_1);
    int total = 0, translated = 0, compiled = 0;
    uint32_t vs_out = 0;
    for (int n = 0; n < 8192; n++) {
        char path[600];
        size_t size = 0, csize = 0;
        int stage = STAGE_VERTEX;
        snprintf(path, sizeof path, "%s/%04d_vs.bin", dir, n);
        uint8_t *blob = load(path, &size);
        if (!blob) { stage = STAGE_FRAGMENT; snprintf(path, sizeof path, "%s/%04d_fs.bin", dir, n); blob = load(path, &size); }
        if (!blob) { stage = STAGE_COMPUTE; snprintf(path, sizeof path, "%s/%04d_cs.bin", dir, n); blob = load(path, &size); }
        if (!blob) { continue; }
        snprintf(path, sizeof path, "%s/%04d_ctrl.bin", dir, n);
        uint8_t *ctrl = load(path, &csize);
        uint32_t coff = ctrl && csize >= 0x48 ? *(uint32_t *)(ctrl + 0x40) : (uint32_t)size, clen = ctrl && csize >= 0x48 ? *(uint32_t *)(ctrl + 0x3C) : 0;
        if (coff + clen > size) coff = (uint32_t)size, clen = 0;
        total++;
        ShaderKey key = {0};
        key.glsl = 1;
        if (stage == STAGE_FRAGMENT) key.vs_out_mask = vs_out;
        maxwell_const_data = blob + coff, maxwell_const_size = clen;
        maxwell_cs_layout = stage == STAGE_COMPUTE && ctrl && csize >= 0xb8 ? ctrl + 0xb0 : NULL;
        ShaderInfo *si = maxwell_translate(blob, coff, stage, &key);
        if (!si->msl) {
            printf("%04d %s: not translated: %s\n", n, stage == STAGE_VERTEX ? "vs" : stage == STAGE_COMPUTE ? "cs" : "fs", si->error);
        } else {
            translated++;
            if (stage == STAGE_VERTEX) vs_out = si->out_mask;
            if (out) {
                snprintf(path, sizeof path, "%s/%04d.%s", out, n, stage == STAGE_VERTEX ? "vert" : stage == STAGE_COMPUTE ? "comp" : "frag");
                FILE *f = fopen(path, "wb");
                if (f) { fputs(si->msl, f); fclose(f); }
            }
            shaderc_compilation_result_t r = shaderc_compile_into_spv(comp, si->msl, strlen(si->msl),
                stage == STAGE_VERTEX ? shaderc_vertex_shader : stage == STAGE_COMPUTE ? shaderc_compute_shader : shaderc_fragment_shader, "shader", "main", opt);
            if (shaderc_result_get_compilation_status(r) == shaderc_compilation_status_success) compiled++;
            else if (!quiet) printf("%04d %s: GLSL does not compile:\n%.600s\n", n, stage == STAGE_VERTEX ? "vs" : stage == STAGE_COMPUTE ? "cs" : "fs", shaderc_result_get_error_message(r));
            else printf("%04d %s: GLSL does not compile\n", n, stage == STAGE_VERTEX ? "vs" : stage == STAGE_COMPUTE ? "cs" : "fs");
            shaderc_result_release(r);
        }
        maxwell_free(si);
        free(blob);
        free(ctrl);
    }
    printf("%d shaders: %d translated, %d compile\n", total, translated, compiled);
    return translated == total && compiled == total ? 0 : 1;
}
