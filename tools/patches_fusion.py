"""FAST Fusion 1.4 (main build E76E60EF4FE21DEC, sdk BBAA095D525B1629): per-instruction patches applied by gen.py.

Each patch replaces one instruction with C that asks the runtime (runtime/hle/fusion_patches.c) and then does what the
instruction did. Every site's instruction word is checked first: another build of the game stops the generator here
instead of getting code written for this one. The addresses were found in this build's main program (and several
were first published by the FZFr project, github.com/Mcm190/FZFr; the code here is our own).

  frame catch-up   main+0xfac74  str w8, [x19, #0x68]   the engine's per-update "draw this update" flags
  vignette         main+0x24494  ldr s5, [x21, #0x94]   C3dFxHdrTonemap.vignetteStrength, copied to its shader
  chromatic        main+0x24508  ldr s6, [x21, #0xb0]   C3dFxHdrTonemap.chromaticScale, copied to its shader
  motion blur      main+0x25160  ldr s0, [x22, #0x40]   C3dFxMotionblur.stretch, times the camera's motion (x)
                   main+0x25170  ldr s0, [x22, #0x40]   (y)
  texture pool     main+0xf7874  ldr x8, [x21, #0x10]   a render target given back to the reusable pool: a second
                   main+0xf57a0  ldr x8, [x21, #0x10]   entry of the same texture is taken out first (the pool's
                   main+0xf568c  ldr x8, [x19, #0x10]   byte size, what the instruction loads, comes back)
  busy waits       SPINS                                loops that only read memory until another thread writes it:
                                                        a CPU pause each time round
"""
import struct

MAIN = 0x7000000000
SDK = 0x7004000000
MAIN_BUILD = 'E76E60EF4FE21DEC'
SDK_BUILD = 'BBAA095D525B1629'


def _word(gen, a):
    return struct.unpack_from('<I', gen.nso.image, a - gen.base)[0]


def _check(gen, a, want):
    w = _word(gen, a)
    if w != want:
        raise ValueError(f'FAST Fusion patch {a:#x}: instruction {w:#010x}, expected {want:#010x}')


def _ldr_s(rt, rn, off):
    return 0xbd400000 | (off // 4) << 10 | rn << 5 | rt


def _float_load(fn, rt, rn, off):
    def patch(gen, a):
        _check(gen, a, _ldr_s(rt, rn, off))
        return (f'{{ extern float {fn}(float); uint32_t w_ = LD32(c->x[{rn}] + {off:#x}); float f_; memcpy(&f_, &w_, 4); '
                f'f_ = {fn}(f_); c->v[{rt}] = 0; memcpy(&c->v[{rt}], &f_, 4); }}  /* {a:#x}: ldr s{rt}, [x{rn}, #{off:#x}] */')
    return patch


def _frame_flags(gen, a):
    _check(gen, a, 0xb9006a68)  # str w8, [x19, #0x68]
    return ('{ extern uint32_t fusion_frame_draw(uint32_t, uint32_t); uint64_t t_ = c->x[19]; '
            'ST32(t_ + 0x68ull, fusion_frame_draw(LD32(t_ + 0x64ull), (uint32_t)c->x[8])); }'
            f'  /* {a:#x}: str w8, [x19, #0x68] */')


def _give_back(pool, tex):
    def patch(gen, a):
        _check(gen, a, 0xf9400800 | pool << 5 | 8)  # ldr x8, [x<pool>, #0x10]
        return (f'{{ extern uint64_t fusion_tex_give_back(uint64_t, uint64_t); '
                f'c->x[8] = fusion_tex_give_back(c->x[{pool}], c->x[{tex}]); }}  /* {a:#x}: ldr x8, [x{pool}, #0x10] */')
    return patch


MAIN_PATCHES = {
    MAIN + 0xfac74: _frame_flags,
    MAIN + 0x24494: _float_load('fusion_fx_vignette', 5, 21, 0x94),
    MAIN + 0x24508: _float_load('fusion_fx_chromatic', 6, 21, 0xb0),
    MAIN + 0x25160: _float_load('fusion_fx_motion_blur', 0, 22, 0x40),
    MAIN + 0x25170: _float_load('fusion_fx_motion_blur', 0, 22, 0x40),
    MAIN + 0xf7874: _give_back(21, 19),
    MAIN + 0xf57a0: _give_back(21, 19),
    MAIN + 0xf568c: _give_back(19, 22),
}

# the first instruction of each busy-wait loop (its branch back goes there) and the word it must hold
MAIN_SPINS = {MAIN + a: w for a, w in {
    0x057000: 0x14000000, 0x256b08: 0xd503201f, 0x256b68: 0xd503201f, 0x256bd4: 0xd503201f,
    0x35262c: 0x6b0902df, 0x352de8: 0x6b0902df, 0x356440: 0x6b1b013f, 0x35762c: 0x6b14013f,
    0x3588b0: 0xeb08017f, 0x358fc8: 0xeb0c01ff, 0x359bc4: 0xeb08017f, 0x35a384: 0xeb0801bf,
    0x35a644: 0xeb0801bf, 0x4c27d0: 0xb9419aa8}.items()}
SDK_SPINS = {SDK + a: w for a, w in {
    0x24b04c: 0xb4ffff14, 0x24b0cc: 0xf9400268, 0x2f7504: 0xb94002ab, 0x557004: 0xaa0803ea,
    0x686f40: 0x9100226b}.items()}


def select(name, build_id):
    """(patches, spins) for this module of FAST Fusion 1.4, or empty ones for anything else."""
    b = build_id.upper()
    if name == 'main' and b.startswith(MAIN_BUILD):
        return MAIN_PATCHES, MAIN_SPINS
    if name == 'sdk' and b.startswith(SDK_BUILD):
        return {}, SDK_SPINS
    return {}, {}
