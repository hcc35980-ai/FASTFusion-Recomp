// Exercise both shader targets with tiny synthetic programs, without a game dump.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "shader.h"

static int check(int stage, const char *file, int texture) {
    uint64_t blob[48] = {0};
    int pc = stage == STAGE_COMPUTE ? 0 : 16;
    if (stage == STAGE_FRAGMENT) blob[9] = 15;
    if (stage == STAGE_COMPUTE) {
        blob[pc++] = 0x73a8; // atomic add
        blob[pc++] = 0;
        blob[pc++] = 0x7b9bULL | (4ULL << 24) | (3ULL << 61); // 2D image store
        blob[pc++] = 15 << 8;
    }
    if (texture) {
        blob[pc++] = 0x7b60ULL | (2ULL << 54) | (1ULL << 61);
        blob[pc++] = 15 << 8;
    }
    blob[pc] = 0x794d;
    for (int glsl = 0; glsl <= 1; glsl++) {
        ShaderKey key = {.glsl = glsl};
        ShaderInfo *s = maxwell_translate((const uint8_t *)blob, sizeof blob, stage, &key);
        if (!s || !s->msl || !strstr(s->msl, glsl ? "void main(" : "main0(") ||
            (stage == STAGE_COMPUTE && !glsl && (!strstr(s->msl, "atomic_fetch_add") || !strstr(s->msl, ".write("))) ||
            (texture && (!s->ntex || !strstr(s->msl, glsl ? "texture(" : ".sample(")))) {
            fprintf(stderr, "%s glsl=%d failed: %s\n", file, glsl, s ? s->error : "no shader");
            return 1;
        }
        if (!glsl) {
            FILE *out = fopen(file, "wb");
            if (!out || fputs(s->msl, out) < 0 || fclose(out)) return 1;
        }
        maxwell_free(s);
    }
    return 0;
}

int main(void) {
    maxwell_gmem_size = 6ull << 30;
    // Address zero wraps to the first byte of the sixth segment in this synthetic test.
    maxwell_gmem_base = 0ull - (5ull << 30);
    metal_split_heap = true;
    if (check(STAGE_VERTEX, "triangle.metal", 0) || check(STAGE_COMPUTE, "segments.metal", 0)) return 1;
    maxwell_gmem_base = 0;
    metal_split_heap = false;
    return check(STAGE_FRAGMENT, "sample.metal", 1) ||
           check(STAGE_COMPUTE, "dispatch.metal", 0);
}
