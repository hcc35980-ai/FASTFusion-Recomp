// translate.c (included before maxwell_translate): the Switch 2 GPU's instruction set. Its shaders (FAST Fusion) are
// not Maxwell code: 16-byte instructions in the encoding NVIDIA has used since Volta ("SM70+": opcode in the low 12
// bits, predicate in 12..15, destination in 16..23, three operand slots A 24..31, B 32..63, C 64..71). The blob has no
// 0x30-byte NVN header: the shader program header is at 0 (same layout: output map at 0x48), code at 0x80, the
// compiler's constants (jump tables: c[1]) after the code at the offset the control section gives (objects.c).
// What the instructions mean is the same machine model as Maxwell's (registers, predicates, attribute addresses,
// texture handles in c[2]), so the output goes through the same helpers and the Metal or Vulkan stage emitter.
// Field positions: recomp notes sm70_isa.md (from Mesa's NAK encoder) + what FAST Fusion's shaders show
// (FSEL 0x008, I2FP 0x045, BRX 0x949, CS2R of register 255 as "zero", texture arguments in pairs with bit 60).
typedef struct { uint64_t lo, hi; } AW;

static uint64_t af(const AW *w, int a, int e) {  // bits [a, e), at most 64 of them
    int n = e - a;
    uint64_t v;
    if (a >= 64) v = w->hi >> (a - 64);
    else if (e <= 64) v = w->lo >> a;
    else v = (w->lo >> a) | (a ? w->hi << (64 - a) : 0);
    return n >= 64 ? v : v & ((1ull << n) - 1);
}
static int64_t asf(const AW *w, int a, int e) {
    int n = e - a;
    int64_t v = (int64_t)af(w, a, e);
    return n < 64 && (v & (1ll << (n - 1))) ? v - (1ll << n) : v;
}
#define AF(a, e) ((int)af(w, (a), (e)))

#define AMP_UREG 168  // uniform registers U0..U62 as r168..r230
#define AMP_BREG 232  // barrier registers B0..B15 as r232..r247: the pc their BSSY named
static uint32_t amp_pc(int64_t code_off) { return (uint32_t)code_off + 8; }  // (the state machine starts at pc 8)

// slot B as a uint expression: a register, an immediate, a constant buffer word or a uniform register
static const char *amp_b(Ctx *c, const AW *w, int form, char *buf) {
    switch (form) {
    case 1: return reg(c, AF(32, 40), buf);
    case 2: case 4: sprintf(buf, "0x%08xu", (uint32_t)af(w, 32, 64)); return buf;
    case 3: case 5:
        if (AF(91, 92)) { fail(c, "ampere: bindless constant buffer"); return "0u"; }
        return cbuf_ref(c, AF(54, 59), AF(38, 54), NULL, buf);
    default: {
        int u = AF(32, 38);
        return u == 63 ? "0u" : reg(c, AMP_UREG + u, buf);
    }
    }
}
#define AB() amp_b(c, w, form, alloca(128))

// a truth table over up to three inputs (bit index a<<2 | b<<1 | c) as an expression; ops: {and, or, not, zero, ones}
static void amp_lut(char *out, unsigned lut, const char *a, const char *b, const char *cc, const char *const *ops) {
    const char *in[3] = {a, b, cc};
    bool dep[3];
    for (int k = 0; k < 3; k++) {
        int bit = 4 >> k;
        dep[k] = false;
        for (int i = 0; i < 8; i++) if (!(i & bit) && ((lut >> i) & 1) != ((lut >> (i | bit)) & 1)) dep[k] = true;
    }
    if (!dep[0] && !dep[1] && !dep[2]) { strcpy(out, (lut & 1) ? ops[4] : ops[3]); return; }
    char *o = out;
    int terms = 0;
    o += sprintf(o, "(");
    for (int i = 0; i < 8; i++) {
        if (!((lut >> i) & 1)) continue;
        bool skip = false;  // (one minterm per combination of the inputs that matter)
        for (int k = 0; k < 3; k++) if (!dep[k] && (i & (4 >> k))) skip = true;
        if (skip) continue;
        if (terms++) o += sprintf(o, " %s ", ops[1]);
        o += sprintf(o, "(");
        int f = 0;
        for (int k = 0; k < 3; k++) {
            if (!dep[k]) continue;
            if (f++) o += sprintf(o, " %s ", ops[0]);
            o += sprintf(o, (i & (4 >> k)) ? "%s%s" : "%s(%s)", (i & (4 >> k)) ? "" : ops[2], in[k]);
        }
        o += sprintf(o, ")");
    }
    sprintf(o, ")");
}
static const char *const amp_bit_ops[] = {"&", "|", "~", "0u", "0xFFFFFFFFu"}, *const amp_bool_ops[] = {"&&", "||", "!", "false", "true"};

static int amp_tex_type(int dim) {
    switch (dim) {
    case 0: return TEXTYPE_1D;
    case 1: return TEXTYPE_2D;
    case 2: return TEXTYPE_3D;
    case 3: return TEXTYPE_CUBE;
    case 4: return TEXTYPE_1D_ARRAY;
    case 5: return TEXTYPE_2D_ARRAY;
    case 7: return TEXTYPE_CUBE_ARRAY;
    default: return -1;
    }
}

// ---- separate textures and samplers in the graphics stages (FAST Fusion's terrain: track Tempesta)
// A graphics stage's driver constants (c[2]) hold the separate textures' handles from 0x168 (128 of them, 8 bytes
// each) and the separate samplers' from 0x568 (found from what the game binds: its vertex stage binds textures
// 16..18 and reads 0x1e8..0x1f8, samplers 0..2 and reads 0x568..0x578). A shader ORs one of each into a handle: in
// a uniform register (ULDC, ULDC, uniform LOP3; the 0xf6x texture ops name that register), or in a register, the
// texture picked from an array by an index (LDC c[2][0x170 + r], LOP3 with c[2][0x568]; the 0x361 texture op).
// Nothing fills c[2] here, so what a register holds is followed through those instructions instead: which texture
// offset, which sampler offset, and for the array the index (kept in a spare register when it is loaded).
#define AMP_SEPTEX 0x168
#define AMP_SEPSMP 0x568
#define AMP_SEPEND 0x668
#define AMP_TREG 248      // r248..r253: the indices of array loads
#define AMP_BL_MAX 8      // textures of an array a 0x361 can pick from (the game binds 2 real ones and a filler)
static struct { uint16_t tex, smp; int16_t idx; } amp_prov[256];  // (smp 1 with tex: not a handle yet, the address of one in c[2])
static int amp_treg_n;
static void amp_prov_reset(void) { memset(amp_prov, 0, sizeof amp_prov); for (int r = 0; r < 256; r++) amp_prov[r].idx = -1; amp_treg_n = 0; }
static void amp_prov_off(int r, int64_t off) {
    amp_prov[r].tex = amp_prov[r].smp = 0, amp_prov[r].idx = -1;
    if (off >= AMP_SEPTEX && off < AMP_SEPSMP) amp_prov[r].tex = (uint16_t)off;
    else if (off >= AMP_SEPSMP && off < AMP_SEPEND) amp_prov[r].smp = (uint16_t)off;
}
// Before an instruction is translated: what its destination will hold (amp_prov_apply sets it afterwards, so the
// instruction itself still sees what its sources held)
static typeof(amp_prov[0]) amp_prov_nv;
static int amp_prov_dst;
static void amp_prov_step(Ctx *c, const AW *w) {
    amp_prov_dst = -1;
    if (c->stage == STAGE_COMPUTE) return;
    int op = AF(0, 12), d = AF(16, 24), a = AF(24, 32), ud = AF(16, 22);
    typeof(amp_prov[0]) nv = {0, 0, -1};
    int dst = -1;
    if (op == 0xab9 && AF(54, 59) == 2 && AF(73, 76) == 4 && ud != 63) {  // ULDC c[2][off]
        dst = AMP_UREG + ud;
        amp_prov_off(RZ, AF(38, 54));
        nv = amp_prov[RZ];
    } else if (op == 0x624 && a == RZ && AF(54, 59) == 2 && !AF(91, 92) && d != RZ) {  // IMAD 0 * x + c[2][off]: a move
        dst = d;
        amp_prov_off(RZ, AF(38, 54));
        nv = amp_prov[RZ];
    } else if (op == 0x811 && !AF(80, 81) && !AF(74, 75) && !AF(72, 73) && d != RZ && a != RZ &&
               (int64_t)af(w, 32, 64) >= AMP_SEPTEX && (int64_t)af(w, 32, 64) < AMP_SEPSMP && amp_treg_n < 6) {
        // LEA: (index << shift) + the array's offset - the address the next LDC c[2][0 + r] reads
        dst = d;
        nv.tex = (uint16_t)af(w, 32, 64), nv.smp = 1;
        nv.idx = (int16_t)(AMP_TREG + amp_treg_n++);
        c->reg_used[nv.idx] = 1; c->reg_used[a] = 1;
        sp(&c->body, "    r%d = r%d << %du;\n", nv.idx, a, AF(75, 80));
    } else if (op == 0xb82 && AF(54, 59) == 2 && AF(73, 76) == 4 && d != RZ && a != RZ && AF(38, 54) == 0 &&
               amp_prov[a].tex && amp_prov[a].smp == 1) {  // LDC c[2][that address]
        dst = d;
        nv = amp_prov[a];
        nv.smp = 0;
    } else if (op == 0xb82 && AF(54, 59) == 2 && AF(73, 76) == 4 && d != RZ) {  // LDC c[2][off (+ r)]
        dst = d;
        amp_prov_off(RZ, AF(38, 54));
        nv = amp_prov[RZ];
        if (a != RZ && nv.tex && amp_treg_n < 6) {
            nv.idx = (int16_t)(AMP_TREG + amp_treg_n++);
            c->reg_used[nv.idx] = 1; c->reg_used[a] = 1;
            sp(&c->body, "    r%d = r%d;\n", nv.idx, a);
        } else if (a != RZ) nv.tex = nv.smp = 0;
    } else if ((op == 0x292 || op == 0xa12 || op == 0x212) && AF(72, 80) == 0xfc) {  // LOP3, a | b: uniform, with c[2], registers
        typeof(amp_prov[0]) x, y = {0, 0, -1};
        if (op == 0x292) {
            int ua = AF(24, 30), ub = AF(32, 38);
            dst = ud == 63 ? -1 : AMP_UREG + ud;
            x = amp_prov[ua == 63 ? RZ : AMP_UREG + ua];
            y = amp_prov[ub == 63 ? RZ : AMP_UREG + ub];
        } else {
            dst = d == RZ ? -1 : d;
            x = amp_prov[a];
            if (op == 0x212) y = amp_prov[AF(32, 40)];
            else if (AF(54, 59) == 2 && !AF(91, 92)) { amp_prov_off(RZ, AF(38, 54)); y = amp_prov[RZ]; }
        }
        memset(&amp_prov[RZ], 0, sizeof amp_prov[RZ]);
        if (x.smp == 1 || y.smp == 1) x.tex = y.tex = 0;  // (an address is no handle)
        if ((x.tex != 0) != (y.tex != 0) && (x.smp != 0) != (y.smp != 0)) {
            nv.tex = x.tex | y.tex, nv.smp = x.smp | y.smp;
            nv.idx = x.tex ? x.idx : y.idx;
        }
    }
    memset(&amp_prov[RZ], 0, sizeof amp_prov[RZ]);
    amp_prov_nv = nv, amp_prov_dst = dst;
}
static void amp_prov_apply(Ctx *c, const AW *w) {
    if (c->stage == STAGE_COMPUTE) return;
    int op = AF(0, 12), d = AF(16, 24), ud = AF(16, 22), dst = amp_prov_dst;
    typeof(amp_prov[0]) nv = amp_prov_nv;
    // every register an instruction may write loses what it held (too many is safe: the texture op then fails)
    int d1 = AF(64, 72);
    // writes a uniform register: surely (uonly: no other register then), or maybe (bit 91 means something else in
    // the texture ops; anything else with it loses both, the safe side)
    bool uonly = op == 0xab9 || op == 0x882 || op == 0xc82 || op == 0x3c2 || op == 0x886 || op == 0x292;
    bool texop = op == 0xb60 || op == 0xb66 || op == 0xb63 || op == 0xb6c || op == 0xb6f || op == 0xb69 || op == 0x361 || (op & 0xff0) == 0xf60;
    // (the instructions that write more than one register: texture results, attribute loads, two-word loads)
    int wide = texop ? 2 : op == 0x321 ? 4 : op == 0xb82 && AF(73, 76) == 5 ? 2 : 1;
    bool udst = uonly || (AF(91, 92) && !texop);
    if (!uonly) for (int k = 0; k < wide && d + k < RZ; k++) amp_prov[d + k] = (typeof(amp_prov[0])){0, 0, -1};
    if (texop) amp_prov[d1] = amp_prov[d1 == RZ ? RZ : d1 + 1] = (typeof(amp_prov[0])){0, 0, -1};
    if (udst && ud != 63) {
        amp_prov[AMP_UREG + ud] = (typeof(amp_prov[0])){0, 0, -1};
        if (op == 0xab9 && AF(73, 76) == 5) amp_prov[AMP_UREG + ud + 1] = (typeof(amp_prov[0])){0, 0, -1};  // (two words)
    }
    if (dst >= 0) amp_prov[dst] = nv;
    memset(&amp_prov[RZ], 0, sizeof amp_prov[RZ]);
}
// The slot of a separate texture joined with a separate sampler (one slot a pair)
static int amp_sep_slot(Ctx *c, int tex, int smp, int type, bool dc, bool array) {
    uint32_t key = 4096u + (uint32_t)((tex - AMP_SEPTEX) / 8) * 32u + (uint32_t)(smp ? (smp - AMP_SEPSMP) / 8 : 0);
    int slot = tex_slot(c, key, type, dc, array);
    ShaderTexture *t = &c->info->tex[slot];
    t->handle_offset = (uint32_t)tex;
    t->bindless = true;
    t->bindless_offset = (uint32_t)(smp ? smp : AMP_SEPSMP);
    return slot;
}

// TEX / TLD / TLD4 / TXD / TXQ with the handle in a constant buffer word (0xb6x). Arguments, in order: [array layer],
// the coordinates, [lod or bias], [texel offset], [depth reference]. With bit 60 they come as two register pairs
// (slot A's register and the next, then slot B's and the next); without it as two runs (layer + coordinates from slot
// A's register, the rest from slot B's). Results: the enabled channels in order into the destination register and the
// next, then the second destination (64..71) and the next.
// 0x361: TEX with the handle in a register (after the coordinates in the argument order): one of the separate
// textures a compute shader has, joined with a separate sampler. Which one is only known when it runs: the handle is
// compared with each separate texture's (the driver constants hold them, maxwell_cs_layout says where), and each
// is a sampler of its own here.
static void amp_sample(Ctx *c, char *out, int slot, const char *const *co, const char *layer,
                       const char *ref, int kind, const char *lod, const char *off) {
    if (c->glsl) {
        glsl_sample(c, out, slot, co, layer, ref, kind, lod, off);
        return;
    }
    const ShaderTexture *t = &c->info->tex[slot];
    char coord[1024], opt[128] = "";
    switch (t->type) {
    case TEXTYPE_1D: case TEXTYPE_1D_ARRAY: snprintf(coord, sizeof coord, "%s", co[0]); break;
    case TEXTYPE_2D: case TEXTYPE_2D_ARRAY:
        snprintf(coord, sizeof coord, "%s", UV2(slot, co[0], co[1]));
        if (off) {
            // A dynamic offset cannot be passed to Metal's constant offset parameter.
            char tmp[1024];
            snprintf(tmp, sizeof tmp, "(%s + float2(%s) / float2(tsize%d(%s).xy))", coord, off, slot, kind == 1 ? lod : "0");
            strcpy(coord, tmp);
        }
        break;
    default: snprintf(coord, sizeof coord, "float3(%s, %s, %s)", co[0], co[1], co[2]); break;
    }
    if (kind == 1) snprintf(opt, sizeof opt, ", level(%s)", lod);
    else if (c->stage != STAGE_FRAGMENT) strcpy(opt, ", level(0.0f)");
    else if (kind == 2) snprintf(opt, sizeof opt, ", bias(%s)", lod);
    snprintf(out, 4096, "float4(t%d.%s(s%d, %s%s%s%s%s%s))", slot, ref ? "sample_compare" : "sample", slot,
             coord, layer ? ", " : "", layer ? layer : "", ref ? ", " : "", ref ? ref : "", opt);
}

static void amp_tex(Ctx *c, const AW *w, int op) {
    int d0 = AF(16, 24), d1 = AF(64, 72), a0 = AF(24, 32), a1 = AF(32, 40);
    uint32_t index = (uint32_t)AF(40, 54), mask = (uint32_t)AF(72, 76);
    bool pairs = AF(60, 61), bl = op == 0x361;
    int bl_n = 0, bl_slot[8], bl_off[8], bl_smp = 0;
    // the graphics stages' separate textures (amp_prov): sep_tex is the texture's offset, sep_idx the register with
    // the array index (-1: that texture itself)
    int sep_tex = 0, sep_smp = 0, sep_idx = -1;
    if ((op & 0xff0) == 0xf60) {  // 0xf6x: 0xb6x with the handle in a uniform register (40..45)
        int ur = AF(40, 46);
        typeof(amp_prov[0]) pv = amp_prov[ur == 63 ? RZ : AMP_UREG + ur];
        if (c->stage == STAGE_COMPUTE || !pv.tex || pv.idx >= 0) { fail(c, "ampere: texture handle in a uniform register (not a known separate texture)"); return; }
        sep_tex = pv.tex, sep_smp = pv.smp;
        op = 0xb60 | (op & 0xf);
    } else if (bl && c->stage != STAGE_COMPUTE) {
        op = 0xb60;
    } else
    if (bl) {
        const uint8_t *lay = maxwell_cs_layout;
        op = 0xb60;
        if (c->stage != STAGE_COMPUTE || !lay || !lay[4]) { fail(c, "ampere: bindless texture (no separate textures known)"); return; }
        int sb = 0x10 + 16 * (lay[0] + lay[1] + lay[2]) + 8 * lay[3];
        bl_n = lay[4] > 8 ? 8 : lay[4];
        bl_smp = sb + 8 * lay[4];
        for (int k = 0; k < bl_n; k++) bl_off[k] = sb + 8 * k;
    } else if (!sep_tex && !(bl && c->stage != STAGE_COMPUTE) && AF(54, 59) != (c->stage == STAGE_COMPUTE ? 0 : 2)) { fail(c, "ampere: texture handle in c[%d]", AF(54, 59)); return; }
    if (op == 0xb6f) {  // TXQ: slot A's register is the level
        int q = AF(62, 64);
        int slot = tex_slot(c, index, -1, false, false);
        if (q != 0) { fail(c, "ampere: txq %d", q); return; }
        char lv[16];
        if (c->stage != STAGE_VERTEX) {
            c->uses_rscale = true;
            sp(&c->body, "    { uint lv = %s; uint4 q = uint4(uint(floor(float(tsize%d(int(lv)).x) * rscale[%d].z / rscale[%d].x + 0.5f)), "
               "uint(floor(float(tsize%d(int(lv)).y) * rscale[%d].w / rscale[%d].y + 0.5f)), uint(tsize%d(int(lv)).z), uint(textureQueryLevels(t%d)));\n",
               reg(c, a0, lv), slot, slot + 1, slot + 1, slot, slot + 1, slot + 1, slot, slot);
        } else {
            sp(&c->body, "    { uint lv = %s; uint4 q = uint4(uint(tsize%d(int(lv)).x), uint(tsize%d(int(lv)).y), uint(tsize%d(int(lv)).z), uint(textureQueryLevels(t%d)));\n",
               reg(c, a0, lv), slot, slot, slot, slot);
        }
        int out[4] = {d0, d0 == RZ ? RZ : d0 + 1, d1, d1 == RZ ? RZ : d1 + 1}, n = 0;
        for (int i = 0; i < 4; i++)
            if (mask & (1u << i)) {
                int r = out[n++];
                if (r != RZ) { c->reg_used[r] = 1; sp(&c->body, "      r%d = q[%d];\n", r, i); }
            }
        sp(&c->body, "    }\n");
        return;
    }
    int type = amp_tex_type(AF(61, 64));
    if (type < 0) { fail(c, "ampere: texture dimension %d", AF(61, 64)); return; }
    if (op == 0xb69) {  // TMML: the level of detail a sample here would use, 8.8 fixed point: relative, then absolute
        bool arr = type == TEXTYPE_1D_ARRAY || type == TEXTYPE_2D_ARRAY || type == TEXTYPE_CUBE_ARRAY;
        int nc = type == TEXTYPE_1D || type == TEXTYPE_1D_ARRAY ? 1 : type == TEXTYPE_2D || type == TEXTYPE_2D_ARRAY ? 2 : 3;
        int slot = tex_slot(c, index, type, false, arr);
        int at = arr ? 1 : 0, na_ = (at + nc + 1) / 2;
        int fl[4] = {a0, na_ > 1 ? a0 + 1 : a1, na_ > 1 ? a1 : a1 + 1, a1 + 1};
        if (at + nc > 4) { fail(c, "ampere: tmml arguments"); return; }
        int cr_[3];
        for (int i = 0; i < nc; i++) { cr_[i] = pairs ? fl[at + i] : a0 + at + i; c->reg_used[cr_[i]] = 1; }
        if (c->stage != STAGE_FRAGMENT) sp(&c->body, "    { float2 ql = float2(0.0f);\n");
        else if (!c->glsl) {
            char uv[160];
            if (nc == 1) sprintf(uv, "as_type<float>(r%d)", cr_[0]);
            else if (nc == 2) sprintf(uv, "float2(as_type<float>(r%d), as_type<float>(r%d))", cr_[0], cr_[1]);
            else sprintf(uv, "float3(as_type<float>(r%d), as_type<float>(r%d), as_type<float>(r%d))", cr_[0], cr_[1], cr_[2]);
            sp(&c->body, "    { float2 ql = float2(t%d.calculate_clamped_lod(s%d, %s), t%d.calculate_unclamped_lod(s%d, %s));\n", slot, slot, uv, slot, slot, uv);
        }
        else if (nc == 1) sp(&c->body, "    { float2 ql = textureQueryLod(t%d, as_type<float>(r%d));\n", slot, cr_[0]);
        else if (nc == 2) sp(&c->body, "    { float2 ql = textureQueryLod(t%d, float2(as_type<float>(r%d), as_type<float>(r%d)));\n", slot, cr_[0], cr_[1]);
        else sp(&c->body, "    { float2 ql = textureQueryLod(t%d, float3(as_type<float>(r%d), as_type<float>(r%d), as_type<float>(r%d)));\n", slot, cr_[0], cr_[1], cr_[2]);
        sp(&c->body, "      uint4 q = uint4(uint(int(ql.y * 256.0f)), uint(ql.x * 256.0f), 0u, 0u);\n");
        int out[4] = {d0, d0 == RZ ? RZ : d0 + 1, d1, d1 == RZ ? RZ : d1 + 1}, n = 0;
        for (int i = 0; i < 4; i++)
            if (mask & (1u << i)) {
                int r = out[n++];
                if (r != RZ) { c->reg_used[r] = 1; sp(&c->body, "      r%d = q[%d];\n", r, i); }
            }
        sp(&c->body, "    }\n");
        return;
    }
    bool array = type == TEXTYPE_1D_ARRAY || type == TEXTYPE_2D_ARRAY || type == TEXTYPE_CUBE_ARRAY;
    int ncoord = type == TEXTYPE_1D || type == TEXTYPE_1D_ARRAY ? 1 : type == TEXTYPE_2D || type == TEXTYPE_2D_ARRAY ? 2 : 3;
    bool dc = (op == 0xb60 || op == 0xb63) && AF(78, 79);
    int slot;
    bool bl_gfx = bl && c->stage != STAGE_COMPUTE;
    if (sep_tex) slot = amp_sep_slot(c, sep_tex, sep_smp, type, dc, array);
    else if (bl_gfx) slot = 0;  // (below, once the handle's register is known)
    else if (bl) {
        for (int k = 0; k < bl_n; k++) {
            bl_slot[k] = tex_slot(c, (uint32_t)bl_off[k] / 4, type, dc, array);
            c->info->tex[bl_slot[k]].bindless = true;
            c->info->tex[bl_slot[k]].bindless_offset = (uint32_t)bl_smp;
        }
        slot = bl_slot[0];
    } else slot = tex_slot(c, index, type, dc, array);
    // the argument registers, in order
    int first[5], nfirst = (array ? 1 : 0) + ncoord, rest[4], ni = 0;
    // (pairs: the arguments split evenly, the first half - rounded up - from slot A's register on, the rest from slot B's)
    int ntot = nfirst + (bl ? 1 : 0), hreg = -1;
    if (op == 0xb60) ntot += (AF(87, 90) == 2 || AF(87, 90) == 3) + AF(76, 77) + (dc ? 1 : 0);
    else if (op == 0xb66) ntot += AF(87, 90) == 3;
    else if (op == 0xb63) ntot += dc ? 1 : 0;
    int na = (ntot + 1) / 2, flat[4];
    for (int i = 0; i < 4; i++) flat[i] = i < na ? a0 + i : a1 + (i - na);
    for (int i = 0; i < nfirst; i++) first[i] = pairs ? (ni < 4 ? flat[ni] : -1) : a0 + i, ni++;
    if (bl) {
        hreg = pairs ? (ni < 4 ? flat[ni] : -1) : a1;
        ni++;
        if (hreg < 0) { fail(c, "ampere: bindless texture takes more than four arguments"); return; }
        c->reg_used[hreg] = 1;
        if (bl_gfx) {
            typeof(amp_prov[0]) pv = amp_prov[hreg];
            if (!pv.tex || pv.smp == 1) { fail(c, "ampere: bindless texture (no separate textures known)"); return; }
            sep_idx = pv.idx;
            bl_n = sep_idx < 0 ? 1 : AMP_BL_MAX;
            for (int k = 0; k < bl_n; k++) {
                if (pv.tex + 8 * k >= AMP_SEPSMP) { bl_n = k; break; }
                bl_slot[k] = amp_sep_slot(c, pv.tex + 8 * k, pv.smp, type, dc, array);
            }
            slot = bl_slot[0];
        }
    }
    for (int i = 0; i < 4; i++) rest[i] = pairs ? (ni + i < 4 ? flat[ni + i] : -1) : a1 + (bl ? 1 : 0) + i;
    int nrest = 0;
#define AMP_NEXT() (rest[nrest] < 0 ? (fail(c, "ampere: texture op %03x takes more than four arguments", op), 0) : rest[nrest++])
    for (int i = 0; i < nfirst; i++) if (first[i] < 0) { fail(c, "ampere: texture op %03x takes more than four arguments", op); return; }
    char cs[3][40], lay[96], call[4096];
    const char *co[3], *layp = NULL;
    int ci = 0;
    if (array) { sprintf(lay, "min(uint(r%d), uint(tsize%d(0).z) - 1u)", first[0], slot); c->reg_used[first[0]] = 1; layp = lay; ci = 1; }
    for (int i = 0; i < ncoord; i++) { sprintf(cs[i], "as_type<float>(r%d)", first[ci + i]); c->reg_used[first[ci + i]] = 1; co[i] = cs[i]; }
    if (op == 0xb60) {  // TEX
        int lod_mode = AF(87, 90), lk = 0;
        char lodv[48], offv[96], drv[48];
        const char *lodp = NULL, *offp = NULL, *drp = NULL;
        if (lod_mode == 2 || lod_mode == 3) {
            int r = AMP_NEXT();
            c->reg_used[r] = 1;
            sprintf(lodv, "as_type<float>(r%d)", r);
            lodp = lodv;
            lk = lod_mode == 2 ? 2 : 1;
        } else if (lod_mode == 1) {
            lk = 1;
            lodp = "0.0f";
        } else if (lod_mode != 0) { fail(c, "ampere: tex lod mode %d", lod_mode); return; }
        if (AF(76, 77)) { int r = AMP_NEXT(); c->reg_used[r] = 1; sprintf(offv, "int2(int(r%d << 28) >> 28, int(r%d << 24) >> 28)", r, r); offp = offv; }
        if (dc) { int r = AMP_NEXT(); c->reg_used[r] = 1; sprintf(drv, "as_type<float>(r%d)", r); drp = drv; }
        if (c->fail) return;
        if (bl_gfx) {  // (the array's index picks the texture; outside the ones kept here: nothing)
            if (sep_idx >= 0) sp(&c->body, "    { uint bh = r%d >> 3; float4 bt = float4(0.0f);\n", sep_idx);
            else sp(&c->body, "    { uint bh = 0u; float4 bt = float4(0.0f);\n");
            for (int k = 0; k < bl_n; k++) {
                amp_sample(c, call, bl_slot[k], co, layp, drp, lk, lodp, offp);
                sp(&c->body, "      %sif (bh == %du) bt = %s;\n", k ? "else " : "", k, call);
            }
            write_tex_result(c, slot, "bt", mask, d0, d1, true, false);
            sp(&c->body, "    }\n");
            return;
        }
        if (bl) {
            sp(&c->body, "    { uint bh = r%d & 0xFFFFFu; float4 bt = float4(0.0f);\n", hreg);
            for (int k = 0; k < bl_n; k++) {
                char hb[128];
                amp_sample(c, call, bl_slot[k], co, layp, drp, lk, lodp, offp);
                sp(&c->body, "      %sif (bh == (%s & 0xFFFFFu)) bt = %s;\n", k ? "else " : "", cbuf_ref(c, 0, bl_off[k], NULL, hb), call);
            }
            write_tex_result(c, slot, "bt", mask, d0, d1, true, false);
            sp(&c->body, "    }\n");
            return;
        }
        amp_sample(c, call, slot, co, layp, drp, lk, lodp, offp);
        write_tex_result(c, slot, call, mask, d0, d1, true, false);
    } else if (op == 0xb66) {  // TLD: texel fetch, integer coordinates
        int lod_mode = AF(87, 90);
        char lodv[32] = "0", xy[3][16];
        if (AF(78, 79)) { fail(c, "ampere: multisample texel fetch"); return; }
        if (lod_mode == 3) { int r = AMP_NEXT(); c->reg_used[r] = 1; sprintf(lodv, "int(r%d)", r); }
        else if (lod_mode != 1) { fail(c, "ampere: tld lod mode %d", lod_mode); return; }
        if (AF(76, 77)) { fail(c, "ampere: texel fetch with an offset"); return; }
        if (c->fail) return;
        for (int i = 0; i < ncoord; i++) sprintf(xy[i], "r%d", first[ci + i]);
        if (!c->glsl) {
            if (type == TEXTYPE_2D || type == TEXTYPE_2D_ARRAY)
                sprintf(call, "float4(t%d.read(%s%s%s, uint(%s)))", slot, RSC2(c, slot, "uint2(%s, %s)", xy[0], xy[1]), array ? ", " : "", array ? layp : "", lodv);
            else if (type == TEXTYPE_3D) sprintf(call, "t%d.read(uint3(%s,%s,%s), uint(%s))", slot, xy[0], xy[1], xy[2], lodv);
            else if (type == TEXTYPE_1D) sprintf(call, "t%d.read(%s, uint(%s))", slot, xy[0], lodv);
            else { fail(c, "ampere: Metal fetch type %d", type); return; }
        }
        else if (type == TEXTYPE_2D) sprintf(call, "texelFetch(t%d, ivec2(%s), %s)", slot, RSC2(c, slot, "uint2(%s, %s)", xy[0], xy[1]), lodv);
        else if (type == TEXTYPE_2D_ARRAY) sprintf(call, "texelFetch(t%d, ivec3(ivec2(%s), int(r%d)), %s)", slot, RSC2(c, slot, "uint2(%s, %s)", xy[0], xy[1]), first[0], lodv);
        else if (type == TEXTYPE_3D) sprintf(call, "texelFetch(t%d, ivec3(%s, %s, %s), %s)", slot, xy[0], xy[1], xy[2], lodv);
        else if (type == TEXTYPE_1D) sprintf(call, "texelFetch(t%d, int(%s), %s)", slot, xy[0], lodv);
        else { fail(c, "ampere: texel fetch on texture type %d", type); return; }
        write_tex_result(c, slot, call, mask, d0, d1, true, false);
    } else if (op == 0xb63) {  // TLD4: gather
        char drv[48], P[400];
        if (AF(76, 78)) { fail(c, "ampere: gather with offsets"); return; }
        if (ncoord != 2) { fail(c, "ampere: gather on texture type %d", type); return; }
        if (c->stage != STAGE_VERTEX) { c->uses_rscale = true; snprintf(P, sizeof P, "uvs(float2(%s, %s), rscale[%d])", co[0], co[1], slot + 1); }
        else snprintf(P, sizeof P, "float2(%s, %s)", co[0], co[1]);
        if (!c->glsl) {
            const char *comma = array ? ", " : "", *slice = array ? layp : "";
            if (dc) {
                int r = AMP_NEXT(); c->reg_used[r] = 1;
                sprintf(call, "t%d.gather_compare(s%d, %s%s%s, as_type<float>(r%d))", slot, slot, P, comma, slice, r);
            } else sprintf(call, "t%d.gather(s%d, %s%s%s, int2(0), component::%c)", slot, slot, P, comma, slice, "xyzw"[AF(87, 89)]);
            if (!c->fail) write_tex_result(c, slot, call, mask, d0, d1, true, false);
            return;
        }
        if (array) { char q[400]; snprintf(q, sizeof q, "float3(%s, float(%s))", P, layp); strcpy(P, q); }
        if (dc) { int r = AMP_NEXT(); c->reg_used[r] = 1; sprintf(drv, "as_type<float>(r%d)", r); sprintf(call, "textureGather(t%d, %s, %s)", slot, P, drv); }
        else sprintf(call, "textureGather(t%d, %s, %d)", slot, P, AF(87, 89));
        if (c->fail) return;
        write_tex_result(c, slot, call, mask, d0, d1, true, false);
    } else if (op == 0xb6c) {  // TXD: explicit derivatives (x and y of each coordinate in turn from slot B's registers)
        if (pairs || array || ncoord != 2 || AF(76, 77)) { fail(c, "ampere: txd form (pairs %d, type %d)", pairs, type); return; }
        char P[400];
        if (c->stage != STAGE_VERTEX) { c->uses_rscale = true; snprintf(P, sizeof P, "uvs(float2(%s, %s), rscale[%d])", co[0], co[1], slot + 1); }
        else snprintf(P, sizeof P, "float2(%s, %s)", co[0], co[1]);
        for (int i = 0; i < 4; i++) c->reg_used[a1 + i] = 1;
        if (!c->glsl) sprintf(call, "t%d.sample(s%d, %s, gradient2d(float2(as_type<float>(r%d), as_type<float>(r%d)), float2(as_type<float>(r%d), as_type<float>(r%d))))",
                slot, slot, P, a1, a1 + 2, a1 + 1, a1 + 3);
        else sprintf(call, "textureGrad(t%d, %s, float2(as_type<float>(r%d), as_type<float>(r%d)), float2(as_type<float>(r%d), as_type<float>(r%d)))",
                slot, P, a1, a1 + 2, a1 + 1, a1 + 3);
        write_tex_result(c, slot, call, mask, d0, d1, true, false);
    } else fail(c, "ampere: texture op %03x", op);
#undef AMP_NEXT
}

// 0xb9b: image store, the image's handle in a driver constants word (as TEX's): coordinates from slot A's register
// on, the enabled channels' values from slot B's. 61..63 is the image's shape: 3 2D, 4 2D array, 5 3D.
static void amp_sust(Ctx *c, const AW *w) {
    int cr = AF(24, 32), dr = AF(32, 40), dim = AF(61, 64);
    uint32_t index = (uint32_t)AF(40, 54), mask = (uint32_t)AF(72, 76);
    if (AF(54, 59) != (c->stage == STAGE_COMPUTE ? 0 : 2)) { fail(c, "ampere: image handle in c[%d]", AF(54, 59)); return; }
    int type = dim == 3 ? TEXTYPE_2D : dim == 4 ? TEXTYPE_2D_ARRAY : dim == 5 ? TEXTYPE_3D : -1;
    if (type < 0) { fail(c, "ampere: image store, shape %d", dim); return; }
    int slot = tex_slot(c, index, type, false, type == TEXTYPE_2D_ARRAY);
    if (c->fail) return;
    c->info->tex[slot].is_image = true;
    char v[4][40];
    int n = 0;
    for (int i = 0; i < 4; i++) {
        if (mask & (1u << i)) { c->reg_used[dr + n] = 1; sprintf(v[i], "as_type<float>(r%d)", dr + n); n++; }
        else strcpy(v[i], "0.0f");
    }
    for (int i = 0; i < (type == TEXTYPE_2D ? 2 : 3); i++) c->reg_used[cr + i] = 1;
    if (!c->glsl) {
        sp(&c->body, "    t%d.write(float4(%s, %s, %s, %s), ", slot, v[0], v[1], v[2], v[3]);
        if (type == TEXTYPE_3D) sp(&c->body, "uint3(r%d,r%d,r%d));\n", cr, cr+1, cr+2);
        else if (type == TEXTYPE_2D_ARRAY) sp(&c->body, "uint2(r%d,r%d), r%d);\n", cr, cr+1, cr+2);
        else sp(&c->body, "uint2(r%d,r%d));\n", cr, cr+1);
    }
    else if (type == TEXTYPE_2D) sp(&c->body, "    imageStore(t%d, ivec2(int(r%d), int(r%d)), float4(%s, %s, %s, %s));\n", slot, cr, cr + 1, v[0], v[1], v[2], v[3]);
    else sp(&c->body, "    imageStore(t%d, ivec3(int(r%d), int(r%d), int(r%d)), float4(%s, %s, %s, %s));\n", slot, cr, cr + 1, cr + 2, v[0], v[1], v[2], v[3]);
}

static void amp_insn(Ctx *c, const AW *w, int64_t off) {
    char t[2600], u[2600], v[2600];
    int op = AF(0, 12), d = AF(16, 24), a = AF(24, 32), cr = AF(64, 72);
    int pr = AF(12, 15);
    bool prn = AF(15, 16);
    if (op == 0x918 || op == 0x91a) return;  // NOP, a scheduling barrier
    if (pr == PT && prn) return;
    bool guarded = pr != PT;
    if (guarded) sp(&c->body, "  if (%s) {\n", P(pr, prn));
    int base = op & 0x1ff, form = op >> 9;
    bool uni = false;  // a uniform twin: destination and sources are uniform registers (and predicates)
    if (AF(91, 92) && (form == 1 || form == 2 || form == 4)) {
        static const short tw[][2] = {{0x90, 0x10}, {0x8c, 0x0c}, {0xa4, 0x24}, {0x91, 0x11}, {0x92, 0x12}, {0x99, 0x19}, {0x96, 0x16},
                                      {0x87, 0x07}, {0x9a, 0x1a}, {0xbf, 0x109}, {0xbd, 0x100}, {0xbe, 0x101}, {0x4d, 0x13}};
        for (size_t k = 0; k < sizeof tw / sizeof tw[0]; k++)
            if (base == tw[k][0]) {
                uni = true;
                base = tw[k][1];
                int ud = AF(16, 22), ua = AF(24, 30), uc = AF(64, 70);
                d = ud == 63 ? RZ : AMP_UREG + ud;
                a = ua == 63 ? RZ : AMP_UREG + ua;
                cr = uc == 63 ? RZ : AMP_UREG + uc;
                if (form == 1) form = 6;  // (slot B: the uniform register at 32)
                op = -1;
                break;
            }
    }
#define UPN(p) ((p) == PT ? PT : uni ? 8 + (p) : (p))
    bool swapped = form == 2 || form == 3 || form == 7;  // slot B is the third source, slot C the second
    bool bmods = form != 2 && form != 4;                 // slot B has |x| (62) and -x (63) bits
#define FA() NA(F(R(a)), AF(72, 73), AF(73, 74))
#define FB() NA(F(AB()), bmods && AF(63, 64), bmods && AF(62, 63))
#define FC() NA(F(R(cr)), AF(75, 76), AF(74, 75))
#define P2() P(UPN(AF(87, 90)), AF(90, 91))
    switch (op) {
    case 0x321: {  // ALD: attribute load, 1..4 words
        int n = AF(74, 76) + 1;
        if (a != RZ || AF(32, 40) != RZ || AF(76, 78)) { fail(c, "ampere: indexed attribute load"); break; }
        for (int i = 0; i < n; i++) attr_load(c, d + i, (uint32_t)AF(40, 50) + 4 * i, NULL);
        break;
    }
    case 0x322: {  // AST
        int n = AF(74, 76) + 1, src = AF(32, 40);
        if (a != RZ || AF(76, 78)) { fail(c, "ampere: indexed attribute store"); break; }
        for (int i = 0; i < n; i++) attr_store(c, src == RZ ? RZ : src + i, (uint32_t)AF(40, 50) + 4 * i);
        break;
    }
    case 0x326: {  // IPA: 78..79 0 "pass" (attr / w: the shader multiplies by w itself), 1 constant, 2 by the state
        uint32_t addr = (uint32_t)AF(64, 72) * 4;
        int freq = AF(78, 80);
        if (addr >= 0x80 && addr < 0x280 && freq == 1) c->flat_mask |= 1u << ((addr - 0x80) >> 4);
        c->ipa_mode = freq == 0 ? 0 : freq == 1 ? 2 : 3;
        c->ipa_mul = RZ;
        attr_load(c, d, addr, NULL);
        c->ipa_mode = -1;
        break;
    }
    case 0x919: {  // S2R: a special register. Lanes: this translation runs every thread as a warp of its own (lane 0)
        switch (AF(72, 80)) {
        case 0x00: set_reg(c, d, "0u"); break;       // lane id
        case 0x39: set_reg(c, d, "0u"); break;       // (the lanes below this one)
        case 0x21: set_reg(c, d, "tid.x"); break;
        case 0x22: set_reg(c, d, "tid.y"); break;
        case 0x23: set_reg(c, d, "tid.z"); break;
        case 0x25: set_reg(c, d, "ctaid.x"); break;
        case 0x26: set_reg(c, d, "ctaid.y"); break;
        case 0x27: set_reg(c, d, "ctaid.z"); break;
        default: fail(c, "ampere: special register %#x", AF(72, 80));
        }
        break;
    }
    case 0x3a1: {  // MATCH: the lanes holding the same value - of a one-lane warp, itself
        int pd = AF(81, 84);
        set_reg(c, d, "1u");
        if (pd != PT) { c->pred_used[pd] = 1; sp(&c->body, "    p%d = true;\n", pd); }
        break;
    }
    case 0x806: case 0x886: {  // VOTE: the ballot of a predicate over the warp's lanes (0x886: into a uniform register)
        int pd = AF(81, 84), ud = AF(16, 22);
        char pb[16];
        const char *in = pred(c, AF(87, 90), AF(90, 91), pb);
        sprintf(t, "(%s ? 1u : 0u)", in);
        if (op == 0x886) { if (ud != 63) set_reg(c, AMP_UREG + ud, t); }
        else set_reg(c, d, t);
        if (pd != PT) { c->pred_used[pd] = 1; sp(&c->body, "    p%d = %s;\n", pd, in); }
        break;
    }
    case 0x389: case 0x589: case 0x989: {  // SHFL: another lane's value - with one lane, its own
        int pd = AF(81, 84);
        set_reg(c, d, R(a));
        if (pd != PT) { c->pred_used[pd] = 1; sp(&c->body, "    p%d = true;\n", pd); }
        break;
    }
    case 0x981: case 0x986: case 0x3a8: {  // LDG / STG / ATOMG: guest memory at register + uniform register + offset
        bool st_ = op == 0x986, atom = op == 0x3a8;
        int ur = atom ? 63 : st_ ? AF(64, 70) : AF(32, 38), type = AF(73, 76);
        bool wide = atom ? AF(72, 73) : AF(90, 91), uwide = AF(72, 73);
        char addr[400], ga[160] = "0ul", gu[160] = "0ul";
        if (a != RZ && wide) snprintf(ga, sizeof ga, "(ulong(%s) << 32 | ulong(%s))", R(a + 1), R(a));
        else if (a != RZ) snprintf(ga, sizeof ga, "ulong(%s)", R(a));
        if (ur != 63 && uwide) snprintf(gu, sizeof gu, "(ulong(%s) << 32 | ulong(%s))", R(AMP_UREG + ur + 1), R(AMP_UREG + ur));
        else if (ur != 63) snprintf(gu, sizeof gu, "ulong(%s)", R(AMP_UREG + ur));
        snprintf(addr, sizeof addr, "(%s + %s + ulong(%lld))", ga, gu, (long long)asf(w, 40, 64));
        if (!atom) { emit_gmem(c, addr, type, st_ ? AF(32, 40) : d, st_); break; }
        static const char *const fn[] = {"atomicAdd", "atomicMin", "atomicMax", NULL, NULL, "atomicAnd", "atomicOr", "atomicXor", "atomicExchange"};
        int aop = AF(87, 91);
        if (c->stage != STAGE_COMPUTE || type > 1 || aop > 8 || !fn[aop]) { fail(c, "ampere: atomic op %d type %d", aop, type); break; }
        c->info->uses_gmem = c->info->uses_gmem_map = c->info->uses_gmem_store = true;
        c->uses_gmem_store = true;
        sp(&c->body, "    { ulong ga = %s - 0x%llxul; bool ok = ga < 0x%llxul;\n", addr, (unsigned long long)maxwell_gmem_base,
           (unsigned long long)maxwell_gmem_size);
        if (!c->glsl) {
            static const char *const ops[] = {"fetch_add", "fetch_min", "fetch_max", NULL, NULL, "fetch_and", "fetch_or", "fetch_xor", "exchange"};
            const char *ty = type && (aop == 1 || aop == 2) ? "int" : "uint";
            sp(&c->body, "      uint old = 0u; if (ok && (ga & 3ul) == 0ul) old = uint(atomic_%s_explicit((device atomic_%s *)(gmem + ga), %s(%s), memory_order_relaxed));\n",
                ops[aop], ty, ty, R(AF(32, 40)));
            if (d != RZ) { c->reg_used[d] = 1; sp(&c->body, "      r%d = old;\n", d); }
            sp(&c->body, "    }\n");
            break;
        }
        sp(&c->body, "      uint fw = ok ? %s(uint(ga)) : 0xFFFFFFFFu;\n", maxwell_gmem_mirror ? "gfind" : "gfindw");
        if (type == 1 && (aop == 1 || aop == 2))
            sp(&c->body, "      uint old = 0u; if (fw != 0xFFFFFFFFu) { uint cur = gfast_.w[fw]; old = cur; gfast_.w[fw] = uint(%s(int(cur), int(%s))); }\n",
               aop == 1 ? "min" : "max", R(AF(32, 40)));
        else sp(&c->body, "      uint old = 0u; if (fw != 0xFFFFFFFFu) old = %s(gfast_.w[fw], %s);\n", fn[aop], R(AF(32, 40)));
        if (d != RZ) { c->reg_used[d] = 1; sp(&c->body, "      r%d = old;\n", d); }
        sp(&c->body, "    }\n");
        break;
    }
    case 0xb82: {  // LDC: c[idx][register + offset]
        int idx = AF(54, 59), type = AF(73, 76);
        if (type != 4 && type != 5) { fail(c, "ampere: ldc of type %d", type); break; }
        int n = type == 5 ? 2 : 1;
        char dynb[16];
        const char *dyn = a == RZ ? NULL : reg(c, a, dynb);
        // LDC.64 R0, c[i][R0 + x]: the address register is also a destination. Read it once before the writes, or the
        // second word comes from c[i][<first word> + x + 4] (as translate.c's Maxwell LDC; FAST Fusion's terrain
        // vertex shader reads its grid corners this way: without it the ground patches fold into thin strips)
        bool overlap = dyn && d != RZ && n > 1 && a >= d && a < d + n;
        if (overlap) { sp(&c->body, "    { uint ldc_addr = %s;\n", dyn); dyn = "ldc_addr"; }
        for (int k = 0; k < n; k++) {
            char cb[128];
            set_reg(c, d == RZ ? RZ : d + k, cbuf_ref(c, idx, AF(38, 54) + 4 * k, dyn, cb));
        }
        if (overlap) sp(&c->body, "    }\n");
        break;
    }
    case 0xab9: {  // ULDC: a constant buffer word (or two) into a uniform register
        int ud = AF(16, 22), type = AF(73, 76);
        if (AF(91, 92) || (type != 4 && type != 5)) { fail(c, "ampere: uldc form"); break; }
        for (int k = 0; k < (type == 5 ? 2 : 1); k++) {
            char cb[128];
            if (ud != 63) set_reg(c, AMP_UREG + ud + k, cbuf_ref(c, AF(54, 59), AF(38, 54) + 4 * k, NULL, cb));
        }
        break;
    }
    case 0x882: case 0xc82: {  // UMOV: an immediate or a uniform register into a uniform register
        int ud = AF(16, 22);
        if (ud != 63) set_reg(c, AMP_UREG + ud, amp_b(c, w, op == 0x882 ? 2 : 6, alloca(128)));
        break;
    }
    case 0x3c2: {  // R2UR: a register into a uniform register
        int ud = AF(16, 22);
        if (ud != 63) set_reg(c, AMP_UREG + ud, R(a));
        break;
    }
    case 0x944:  // CALL: a jump (the caller puts the return offset in a register itself; the function ends in RET)
        sp(&c->body, "    pc = %uu; continue;\n", amp_pc(off + 16 + 4 * asf(w, 34, 82)));
        break;
    case 0x547:  // BRA on a uniform predicate (24..26, not 27)
        sp(&c->body, "    if (%s) { pc = %uu; continue; }\n", P(AF(24, 27) == PT ? PT : 8 + AF(24, 27), AF(27, 28)), amp_pc(off + 16 + 4 * asf(w, 34, 82)));
        break;
    case 0x942: break;  // BREAK: this thread leaves the barrier's set; the branch that follows does the leaving
    case 0xb60: case 0xb66: case 0xb63: case 0xb6c: case 0xb6f: case 0xb69: case 0x361: amp_tex(c, w, op); break;
    case 0xf60: case 0xf66: case 0xf63: case 0xf6c: amp_tex(c, w, op); break;  // (the handle in a uniform register)
    case 0xb9b: amp_sust(c, w); break;
    case 0x947:  // BRA (its own condition in 87..90)
        if (AF(87, 90) != PT || AF(90, 91)) sp(&c->body, "    if (%s) { pc = %uu; continue; }\n", P2(), amp_pc(off + 16 + 4 * asf(w, 34, 82)));
        else sp(&c->body, "    pc = %uu; continue;\n", amp_pc(off + 16 + 4 * asf(w, 34, 82)));
        break;
    case 0x950:  // RET: to the code offset in the register + the instruction's own offset, as BRX
    case 0x949:  // BRX: to the code offset in the register (from the jump table in c[1]) + the branch's own offset
        sp(&c->body, "    pc = %s + %uu; continue;\n", R(a), amp_pc(off + 16 + 4 * asf(w, 34, 82)));
        break;
    case 0x945:  // BSSY: the barrier register names where the paths meet again
        sprintf(t, "%uu", amp_pc(off + 16 + 4 * asf(w, 34, 64)));
        set_reg(c, AMP_BREG + AF(16, 20), t);
        break;
    case 0x941:  // BSYNC: go there
        if (AF(87, 90) != PT || AF(90, 91)) sp(&c->body, "    if (%s) { pc = %s; continue; }\n", P2(), R(AMP_BREG + AF(16, 20)));
        else sp(&c->body, "    pc = %s; continue;\n", R(AMP_BREG + AF(16, 20)));
        break;
    case 0x94d: sp(&c->body, c->branchy ? "    exit_now = true; break;\n" : "    break;\n"); break;  // EXIT
    case 0x95b:  // KILL
        c->info->uses_discard = true;
        sp(&c->body, c->stage == STAGE_FRAGMENT ? (c->glsl ? "    discard;\n" : "    discard_fragment();\n") : "    /* kill */\n");
        break;
    case 0x805:  // CS2R of special register 255: zero (bit 80: into two registers)
        if (AF(72, 80) != 0xff) { fail(c, "ampere: cs2r %d", AF(72, 80)); break; }
        set_reg(c, d, "0u");
        if (AF(80, 81) && d != RZ) set_reg(c, d + 1, "0u");
        break;
    case 0x81c: {  // PLOP3: two predicates from truth tables over three
        char e0[400], e1[400], s0[16], s1[16], s2[16];
        int p0 = AF(81, 84), p1 = AF(84, 87);
        unsigned lut0 = (unsigned)AF(64, 67) | (unsigned)AF(72, 77) << 3, lut1 = (unsigned)AF(16, 24);
        sp(&c->body, "    { bool x0 = %s, x1 = %s, x2 = %s;\n", pred(c, AF(87, 90), AF(90, 91), s0), pred(c, AF(77, 80), AF(80, 81), s1),
           pred(c, AF(68, 71), AF(71, 72), s2));
        amp_lut(e0, lut0, "x0", "x1", "x2", amp_bool_ops);
        amp_lut(e1, lut1, "x0", "x1", "x2", amp_bool_ops);
        if (p0 != PT) { c->pred_used[p0] = 1; sp(&c->body, "      p%d = %s;\n", p0, e0); }
        if (p1 != PT) { c->pred_used[p1] = 1; sp(&c->body, "      p%d = %s;\n", p1, e1); }
        sp(&c->body, "    }\n");
        break;
    }
    case 0x822: {  // FSWZADD: slot A and slot C by the pixel's place in its quad
        uint32_t swz = (uint32_t)AF(32, 40);
        if (c->stage != STAGE_FRAGMENT) sprintf(t, "as_type<uint>(%s + %s)", F(R(a)), F(R(cr)));
        else { c->uses_lane = true; sprintf(t, "as_type<uint>(fswzadd(%s, %s, 0x%02xu, lane))", F(R(a)), F(R(cr)), swz); }
        set_reg(c, d, t);
        break;
    }
    case 0xf89: {  // SHFL, lane and clamp immediate: the value of another pixel of the quad
        int mode = AF(58, 60), lane = AF(53, 58);
        if (c->stage != STAGE_FRAGMENT) set_reg(c, d, R(a));
        else if (!c->glsl) {
            static const char *const ops[] = {"simd_shuffle", "simd_shuffle_up", "simd_shuffle_down", "simd_shuffle_xor"};
            sprintf(t, "%s(%s, ushort(%d))", ops[mode], R(a), lane);
            set_reg(c, d, t);
        }
        else if (maxwell_glsl_quad_deriv && mode == 3 && lane >= 1 && lane <= 3) {
            sprintf(t, "as_u(qswap%d(as_f(%s)))", lane, R(a));
            c->quad_used = true;
            set_reg(c, d, t);
        } else if (maxwell_glsl_quad_deriv) set_reg(c, d, R(a));
        else {
            static const char *const fn[] = {"subgroupShuffle", "subgroupShuffleUp", "subgroupShuffleDown", "subgroupShuffleXor"};
            sprintf(t, "%s(%s, %du)", fn[mode], R(a), lane);
            set_reg(c, d, t);
        }
        break;
    }
    default:
        if ((base == 0x24 || base == 0x100 || base == 0x11 || base == 0x27) && AF(81, 84) != PT) {
            fail(c, "ampere: op %03x writes a predicate (%d)", op & 0xfff, AF(81, 84));
            break;
        }
        switch (base) {
        case 0x21: sprintf(t, "%s + %s", FA(), FB()); set_reg(c, d, FRES(t, AF(77, 78))); break;  // FADD
        case 0x20: sprintf(t, "%s * %s", FA(), FB()); set_reg(c, d, FRES(t, AF(77, 78))); break;  // FMUL
        case 0x23:  // FFMA
            sprintf(t, "%s * %s + %s", FA(), swapped ? FC() : FB(), swapped ? FB() : FC());
            set_reg(c, d, FRES(t, AF(77, 78)));
            break;
        case 0x09: {  // FMNMX: the predicate picks min (true) or max
            int sp_ = AF(87, 90);
            bool sn = AF(90, 91);
            const char *x = FA(), *y = FB();
            if (sp_ == PT) sprintf(t, "as_type<uint>(%s(%s, %s))", sn ? "fmax" : "fmin", x, y);
            else sprintf(t, "as_type<uint>(%s ? fmin(%s, %s) : fmax(%s, %s))", P(sp_, sn), x, y, x, y);
            set_reg(c, d, t);
            break;
        }
        case 0x0a: {  // FSET: the compare, combined with a predicate like FSETP, as 1.0f / 0.0f
            // (not all ones: both uses in FAST Fusion do float arithmetic with the result - an atan2's "+ pi when
            // x < 0", and the normal filter before the lighting pass, which counts its valid samples from it and
            // divides by the count. All ones there was a NaN count: NaN normals for the whole G-buffer, and a
            // lighting pass that mirrored the environment at full strength over the paint - the ship select's
            // beige ships without their stripes.)
            int comb = AF(74, 76);
            char cmp[512];
            fcmp_expr(cmp, AF(76, 80), FA(), FB());
            if (comb > 2) { fail(c, "ampere: fset combine %d", comb); break; }
            if (AF(87, 90) == PT && !AF(90, 91) && comb == 0) sprintf(t, "(%s ? 0x3f800000u : 0u)", cmp);
            else sprintf(t, "((%s %s %s) ? 0x3f800000u : 0u)", cmp, bool_op(comb), P2());
            set_reg(c, d, t);
            break;
        }
        case 0x0b: case 0x0c: {  // FSETP / ISETP: compare, combined with a predicate
            int pd = UPN(AF(81, 84)), comb = AF(74, 76);
            if (base == 0x0b) fcmp_expr(u, AF(76, 80), FA(), FB());
            else icmp_expr(u, AF(76, 79), R(a), AB(), AF(73, 74));
            if (base == 0x0c && AF(72, 73)) { fail(c, "ampere: isetp.ex"); break; }
            if (comb > 2) { fail(c, "ampere: setp combine %d", comb); break; }
            if (pd == PT) break;
            c->pred_used[pd] = 1;
            if (AF(87, 90) == PT && !AF(90, 91) && comb == 0) sp(&c->body, "    p%d = %s;\n", pd, u);
            else sp(&c->body, "    p%d = %s %s %s;\n", pd, u, bool_op(comb), P2());
            break;
        }
        case 0x07: case 0x08:  // SEL, FSEL
            sprintf(t, "(%s ? %s : %s)", P2(), R(a), AB());
            set_reg(c, d, t);
            break;
        case 0x02: set_reg(c, d, AB()); break;  // MOV
        case 0x108: {  // MUFU
            static const char *const fn[] = {"cos(%s)", "sin(%s)", "ex2(%s)", "lg2(%s)", "(1.0f / %s)", "rsqrt(%s)", NULL, NULL, "sqrt(%s)", "tanh(%s)"};
            int f = AF(74, 80);
            if (f > 9 || !fn[f]) { fail(c, "ampere: mufu %d", f); break; }
            sprintf(u, fn[f], FB());
            set_reg(c, d, FRES(u, false));
            break;
        }
        case 0x10: {  // IADD3 (72 / 63 / 75: minus that operand)
            const char *s1 = swapped ? R(cr) : AB(), *s2 = swapped ? AB() : R(cr);
            bool n1 = swapped ? AF(75, 76) : bmods && AF(63, 64), n2 = swapped ? bmods && AF(63, 64) : AF(75, 76);
            bool xc = AF(74, 75);  // .X: with the carries of an earlier add (two predicates), "minus" is the complement
            int co0 = UPN(AF(81, 84)), co1 = UPN(AF(84, 87));
            if (xc || co0 != PT || co1 != PT) {  // in 64 bits: the carries out are bits 32 and 33
                const char *ng = xc ? "~" : "0u - ";
                sp(&c->body, "    { ulong s = ulong(%s%s) + ulong(%s%s) + ulong(%s%s)", AF(72, 73) ? ng : "", R(a), n1 ? ng : "", s1, n2 ? ng : "", s2);
                if (xc) sp(&c->body, " + (%s ? 1ul : 0ul) + (%s ? 1ul : 0ul)", P(UPN(AF(87, 90)), AF(90, 91)), P(UPN(AF(77, 80)), AF(80, 81)));
                sp(&c->body, ";\n");
                if (co0 != PT) { c->pred_used[co0] = 1; sp(&c->body, "      p%d = (s & 0x100000000ul) != 0ul;\n", co0); }
                if (co1 != PT) { c->pred_used[co1] = 1; sp(&c->body, "      p%d = (s & 0x200000000ul) != 0ul;\n", co1); }
                if (d != RZ) { c->reg_used[d] = 1; sp(&c->body, "      r%d = uint(s);\n", d); }
                sp(&c->body, "    }\n");
                break;
            }
            sprintf(t, "%s%s %s %s %s %s", AF(72, 73) ? "0u - " : "", R(a), n1 ? "-" : "+", s1, n2 ? "-" : "+", s2);
            set_reg(c, d, t);
            break;
        }
        case 0x13: sprintf(t, "uint(abs(int(%s)))", AB()); set_reg(c, d, t); break;  // IABS
        case 0x27: {  // the high word of a * b, + c (the compiler's divisions by a constant)
            const char *m2 = swapped ? R(cr) : AB(), *ad = swapped ? AB() : R(cr);
            if (!c->glsl) {
                const char *ty = AF(73, 74) ? "int" : "uint";
                sp(&c->body, "    { uint mr = uint(mulhi(%s(%s), %s(%s))) + %s;\n", ty, R(a), ty, m2, ad);
            }
            else if (AF(73, 74)) sp(&c->body, "    { int mh, ml; imulExtended(int(%s), int(%s), mh, ml); uint mr = uint(mh) + %s;\n", R(a), m2, ad);
            else sp(&c->body, "    { uint mh, ml; umulExtended(%s, %s, mh, ml); uint mr = mh + %s;\n", R(a), m2, ad);
            if (d != RZ) { c->reg_used[d] = 1; sp(&c->body, "      r%d = mr;\n", d); }
            sp(&c->body, "    }\n");
            break;
        }
        case 0x24:  // IMAD
            sprintf(t, "%s * %s + %s", R(a), swapped ? R(cr) : AB(), swapped ? AB() : R(cr));
            set_reg(c, d, t);
            break;
        case 0x17: {  // IMNMX
            int sp_ = AF(87, 90);
            bool sn = AF(90, 91), sg = AF(73, 74);
            const char *x = R(a), *y = AB();
            const char *f = sg ? "uint(%s(int(%s), int(%s)))" : "%s(%s, %s)";
            char mn[600], mx[600];
            sprintf(mn, f, "min", x, y);
            sprintf(mx, f, "max", x, y);
            if (sp_ == PT) strcpy(t, sn ? mx : mn);
            else sprintf(t, "(%s ? %s : %s)", P(sp_, sn), mn, mx);
            set_reg(c, d, t);
            break;
        }
        case 0x11: {  // LEA: (a << shift) + b
            if (AF(80, 81) || AF(74, 75) || AF(72, 73)) { fail(c, "ampere: lea form"); break; }
            sprintf(t, "(%s << %du) + %s", R(a), AF(75, 80), swapped ? R(cr) : AB());
            set_reg(c, d, t);
            break;
        }
        case 0x12: {  // LOP3
            const char *s1 = swapped ? R(cr) : AB(), *s2 = swapped ? AB() : R(cr);
            amp_lut(t, (unsigned)AF(72, 80), R(a), s1, s2, amp_bit_ops);
            int pd = UPN(AF(81, 84));
            if (pd != PT) {  // the predicate output: the result isn't zero (with 80, and the predicate at 87)
                c->pred_used[pd] = 1;
                if (AF(87, 90) == PT && AF(90, 91)) sp(&c->body, "    p%d = (%s) != 0u;\n", pd, t);
                else sp(&c->body, "    p%d = ((%s) != 0u) %s %s;\n", pd, t, AF(80, 81) ? "&&" : "||", P2());
            }
            set_reg(c, d, t);
            break;
        }
        case 0x109: sprintf(t, "popcount(%s%s)", AF(63, 64) ? "~" : "", AB()); set_reg(c, d, t); break;  // POPC
        case 0x100: {  // FLO: highest set bit (signed: highest bit unlike the sign), or the shift that brings it to the top
            sprintf(u, AF(73, 74) ? "findMSB(int(%s%s))" : "findMSB(%s%s)", AF(63, 64) ? "~" : "", AB());
            if (AF(74, 75)) sprintf(t, "(%s < 0 ? 0xFFFFFFFFu : uint(31 - %s))", u, u);
            else sprintf(t, "uint(%s)", u);
            set_reg(c, d, t);
            break;
        }
        case 0x101: sprintf(t, "bitfieldReverse(%s)", AB()); set_reg(c, d, t); break;  // BREV
        case 0x19: {  // SHF: {high (slot C / B), low (slot A)} shifted; 73..74 type, 75 wrap, 76 right, 80 the high word
            int ty = AF(73, 75);
            bool wrap = AF(75, 76), right = AF(76, 77), hi = AF(80, 81);
            const char *lo_ = R(a), *sh = swapped ? R(cr) : AB(), *hi_ = swapped ? AB() : R(cr);
            if (ty < 2) { fail(c, "ampere: 64-bit shift"); break; }
            sp(&c->body, "    { uint sl = %s, sh_ = %s, sn = %s;\n", lo_, hi_, sh);
            if (wrap) sp(&c->body, "      sn &= 31u;\n");
            if (d != RZ) {
                c->reg_used[d] = 1;
                if (right && hi) sp(&c->body, ty == 2 ? "      r%d = uint(int(sh_) >> min(sn, 31u));\n" : "      r%d = sn >= 32u ? 0u : sh_ >> sn;\n", d);
                else if (right) sp(&c->body, "      r%d = sn == 0u ? sl : sn >= 32u ? (sn >= 64u ? 0u : sh_ >> (sn - 32u)) : (sl >> sn) | (sh_ << (32u - sn));\n", d);
                else if (hi) sp(&c->body, "      r%d = sn == 0u ? sh_ : sn >= 32u ? (sn >= 64u ? 0u : sl << (sn - 32u)) : (sh_ << sn) | (sl >> (32u - sn));\n", d);
                else sp(&c->body, "      r%d = sn >= 32u ? 0u : sl << sn;\n", d);
            }
            sp(&c->body, "    }\n");
            break;
        }
        case 0x16:  // PRMT (bytes picked by index)
            if (AF(72, 75)) { fail(c, "ampere: prmt mode %d", AF(72, 75)); break; }
            sprintf(t, "prmt(%s, %s, %s)", R(a), swapped ? AB() : R(cr), swapped ? R(cr) : AB());
            set_reg(c, d, t);
            break;
        case 0x1a:  // SGXT: the low n bits, sign- or zero-extended
            sp(&c->body, "    { uint sv = %s, sb = %s;\n", R(a), AB());
            if (d != RZ) {
                c->reg_used[d] = 1;
                sp(&c->body, AF(73, 74) ? "      r%d = sb == 0u ? 0u : sb >= 32u ? sv : uint(bitfieldExtract(int(sv), 0, int(sb)));\n"
                                        : "      r%d = sb == 0u ? 0u : sb >= 32u ? sv : bitfieldExtract(sv, 0, int(sb));\n", d);
            }
            sp(&c->body, "    }\n");
            break;
        case 0x105: {  // F2I: 72 signed, 75..76 size (1: 16 bits), 78..79 rounding
            static const char *const rnd[] = {"rint(%s)", "floor(%s)", "ceil(%s)", "trunc(%s)"};
            int size = AF(75, 77);
            bool sg = AF(72, 73);
            if (size != 1 && size != 2) { fail(c, "ampere: f2i size %d", size); break; }
            sprintf(u, rnd[AF(78, 80)], FB());
            if (sg) sprintf(t, "(isnan(%s) ? 0u : uint(int(clamp(%s, %s))))", u, u, size == 1 ? "-32768.0f, 32767.0f" : "-2147483648.0f, 2147483520.0f");
            else sprintf(t, "(isnan(%s) ? 0u : uint(clamp(%s, 0.0f, %s)))", u, u, size == 1 ? "65535.0f" : "4294967040.0f");
            set_reg(c, d, t);
            break;
        }
        case 0x106: case 0x45:  // I2F, I2FP (74: signed)
            sprintf(t, AF(74, 75) ? "as_type<uint>(float(int(%s)))" : "as_type<uint>(float(%s))", AB());
            set_reg(c, d, t);
            break;
        case 0x107: {  // FRND
            static const char *const rnd[] = {"rint(%s)", "floor(%s)", "ceil(%s)", "trunc(%s)"};
            sprintf(u, rnd[AF(78, 80)], FB());
            set_reg(c, d, FRES(u, false));
            break;
        }
        case 0x104: set_reg(c, d, FRES(FB(), false)); break;  // F2F between 32-bit floats
        case 0x30: {  // HADD2 to a 32-bit float, of zero and a half (60..62: 0 / 2 the low half, 3 the high half): a half widened
            int hs = AF(60, 62), hb = AF(32, 40);
            if (form != 1 || !AF(78, 79) || a != RZ || hs == 1) { fail(c, "ampere: hadd2 form"); break; }
            sprintf(t, "as_type<uint>(h2f(%s%s))", R(hb), hs == 3 ? " >> 16" : "");
            set_reg(c, d, t);
            break;
        }
        default: fail(c, "ampere: unknown instruction %03x (%016llx_%016llx) at %#llx", op, (unsigned long long)w->hi, (unsigned long long)w->lo, (long long)off + 0x80);
        }
    }
    (void)v;
    if (guarded) sp(&c->body, "  }\n");
#undef FA
#undef FB
#undef FC
#undef P2
}

static ShaderInfo *ampere_translate(const uint8_t *blob, size_t max_size, int stage, const ShaderKey *key) {
    ShaderInfo *info = calloc(1, sizeof *info);
    info->stage = stage;
    Ctx *c = calloc(1, sizeof *c);
    c->info = info;
    c->key = key;
    c->stage = stage;
    c->ipa_mode = -1;
    c->glsl = key && key->glsl;
    c->lmem_words = LMEM_WORDS;
    size_t code_off = stage == STAGE_COMPUTE ? 0 : 0x80;  // (compute: no header)
    if (max_size < code_off + 0x10) fail(c, "ampere: no program");
    if (c->fail) { free(c); return info; }
    const AW *code = (const AW *)(blob + code_off);
    if (stage == STAGE_FRAGMENT) {
        c->omap_target = *(const uint32_t *)(blob + 0x48);
        c->omap_depth = (*(const uint32_t *)(blob + 0x4C) >> 1) & 1;
    }
    size_t n = (max_size - code_off) / 16, end = 0;
    if (n > 16384) n = 16384;
#define W_OP(i) ((int)(code[i].lo & 0xFFF))
#define W_TARGET(i, e) ((int64_t)(i) * 16 + 16 + 4 * asf(&code[i], 34, (e)))
    for (size_t i = 0; i < n; i++) {  // up to the padding: a branch to itself after the last EXIT, or zeros
        if (W_OP(i) == 0x947 && W_TARGET(i, 82) == (int64_t)i * 16) break;
        if (!code[i].lo && !code[i].hi) break;
        end = i + 1;
    }
    uint8_t *label = calloc(end + 1, 1);
    bool any_branch = false;
    label[0] = 1;
    for (size_t i = 0; i < end; i++) {
        int op = W_OP(i);
        if (op == 0x947 || op == 0x945 || op == 0x944 || op == 0x547) {
            int64_t t = W_TARGET(i, op == 0x945 ? 64 : 82);
            if (t < 0 || t % 16 || (size_t)(t / 16) > end) { fail(c, "ampere: branch out of the program at %#zx", i * 16 + 0x80); break; }
            label[t / 16] = 1;
            any_branch = true;
        } else if (op == 0x949) {  // BRX: every code offset its table can hold (the compiler's constants)
            any_branch = true;
            int64_t base = W_TARGET(i, 82);
            for (uint32_t k = 0; maxwell_const_data && k + 4 <= maxwell_const_size; k += 4) {
                uint32_t e;
                memcpy(&e, maxwell_const_data + k, 4);
                int64_t t = base + e;
                if (t >= 0 && t % 16 == 0 && (size_t)(t / 16) < end) label[t / 16] = 1;
            }
            if (!maxwell_const_data || !maxwell_const_size) { fail(c, "ampere: indirect branch without its table"); break; }
        } else if (op == 0x941) any_branch = true;
        else if (op == 0x950) {  // RET: back to any instruction a register may name - the ones after the calls
            any_branch = true;
            for (size_t k = 0; k < end; k++) if (W_OP(k) == 0x944 && k + 1 <= end) label[k + 1] = 1;
        }
        if (op == 0x944 && i + 1 <= end) label[i + 1] = 1;
    }
    c->branchy = any_branch;
    amp_prov_reset();
    static int annotate = -1;
    if (annotate < 0) annotate = getenv("LARECOMP_SAVE_MSL") != NULL;
    for (size_t i = 0; i < end && !c->fail; i++) {
        if (any_branch && label[i]) {
            sp(&c->body, "  case %uu:\n", amp_pc((int64_t)i * 16));
            // (what the registers held is kept across a branch target: these handles are loaded once, at the top)
        }
        amp_prov_step(c, &code[i]);
        if (annotate) sp(&c->body, "    // %zx: %016llx_%016llx\n", i * 16 + 0x80, (unsigned long long)code[i].hi, (unsigned long long)code[i].lo);
        amp_insn(c, &code[i], (int64_t)i * 16);
        amp_prov_apply(c, &code[i]);
        info->num_insts++;
    }
#undef W_OP
#undef W_TARGET
    free(label);
    if (c->fail) { free(c->body.buf); free(c); return info; }
    if (c->glsl) return glsl_finish(c, any_branch, false);
    if (stage == STAGE_VERTEX && info->ntex > MSL_MAX_SAMPLERS) {
        fail(c, "ampere: too many vertex samplers for Metal");
        free(c->body.buf); free(c); return info;
    }
    return msl_finish(c, blob, any_branch, false, true);
}
