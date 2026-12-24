/* DV2D72-A full runtime E3MAIN.MOD (E3M2 v3, kind=3, build 7262).
   Replaces DV2D62's hardcoded E3HOST.SYS: loads unsigned E3M2 v3 E3BODY.MOD (kind=4)
   and E3DV2.MOD (kind=2) from CF with zero hardcoded hashes or relocations,
   and exposes the full DV2D62 Bridge + HostV1 (E300_CACHE_TABLES) runtime. */
#include "interface59.h"
#include "module_abi_v1.h"

typedef unsigned U;
typedef unsigned char B;
typedef struct { ModuleV1 m; U ws[16]; } Slot;
typedef struct {
    Bridge bridge;
    HostV1 host;
    Slot slot[2];
    E300DevelopV1 dev;
    U seq, used, raw[4], claimed;
    E300JobV1 shots[10], orf[10];
} Control;

#define C ((Control *)BR)
#define S S59
#define E3M2_MAGIC 0x324d3345u
#define E3M2_HDR   56u
#define HOST_VER   72u

_Static_assert(sizeof(Control) < 1024, "control");

static U next(void) { if (!++C->seq) ++C->seq; return C->seq; }
static void ticket(U slot, U img) {
    C->shots[slot] = (E300JobV1){ sizeof(E300CaptureV1), 1, S[7], next(), img };
    C->orf[slot] = (E300JobV1){ 20, 2, S[7], next(), img };
}
static void stored(U slot, U img) {
    E300JobV1 *j = &C->orf[slot]; Slot *s = C->slot + 1;
    if (BR->dv && j->job_id && j->image_id == img && j->mount_generation == S[7]) {
        s->m.event(s->ws, E300_STORED_ORF, j, 20);
        j->job_id = 0;
    }
}
static void reset(void) {
    E300JobV1 j = { 20, 0, S[7], 0, 0 };
    for (U k = 0; k < 2; k++) {
        Slot *s = &C->slot[k];
        if (k ? BR->dv : BR->rt) s->m.event(s->ws, E300_MOUNT_END, &j, 20);
    }
    for (U i = 0; i < 10; i++) C->shots[i].job_id = C->orf[i].job_id = 0;
    C->dev.job.job_id = C->claimed = 0;
}
static U bind(U image) {
    if (C->dev.job.job_id) return 0;
    C->dev.job = (E300JobV1){ sizeof(E300DevelopV1), 3, S[7], next(), image };
    C->claimed = 0; return 1;
}
static U claim(U image) {
    E300JobV1 *j = &C->dev.job;
    if (C->claimed || !j->job_id || j->mount_generation != S[7] || j->image_id != image) return 0;
    C->claimed = 1; return 1;
}
static void end(U bad) {
    E300DevelopV1 *r = &C->dev; Slot *s = C->slot + 1;
    if (r->job.job_id && C->claimed == 2) {
        r->job.struct_bytes = 20;
        s->m.event(s->ws, bad ? 6 : 5, r, 20);
    }
    r->job.job_id = C->claimed = 0;
}
static U prepare(U image, void *scratch, const B *p, U grain, U seed, U width, U bytes) {
    E300DevelopV1 *r = &C->dev; Slot *s = C->slot + 1;
    if (!BR->dv || C->claimed != 1 || image != r->job.image_id || r->job.mount_generation != S[7]) return 0;
    *r = (E300DevelopV1){ r->job, scratch, bytes, p, width, width * 3 / 4, width * 2, grain, seed, 0, 0 };
    if (s->m.event(s->ws, 2, r, sizeof *r) == 1) { C->claimed = 2; return 1; }
    r->job.job_id = 0; return 0;
}
static U row(U *dst) {
    E300DevelopV1 *r = &C->dev; Slot *s = C->slot + 1;
    r->pixels = (void *)dst;
    if (S[7] != r->job.mount_generation || s->m.event(s->ws, 3, r, sizeof *r) != 1) return 0;
    r->y++; return 1;
}

static int diff(const volatile uint32_t *a, U n) {
    const volatile uint32_t *b = (void *)((U)a ^ 0xc0000000u);
    while (n) { if (*a++ != *b++) return 1; n -= 4; }
    return 0;
}
static int32_t service(uint32_t id, void *arg, uint32_t bytes) {
    E300CacheV1 *r = arg;
    if (id != 8 || !r || bytes != sizeof *r || r->struct_bytes != bytes || r->edge_bytes != 294912 ||
        r->curve_bytes != 804 || r->edge != C->dev.scratch || (U)r->curve != (U)r->edge + 295040)
        return -1;
    const volatile uint32_t *p = (void *)((U)r->edge ^ 0xc0000000u);
    for (U i = 0; i < 294912 / 4; i += 4) (void)p[i];
    if (diff(r->edge, 294912) || diff(r->curve, 804)) return -1;
    r->edge = (void *)p;
    r->curve = (void *)((U)r->curve ^ 0xc0000000u);
    return 0;
}

static U index59(U x) {
    if ((x >> 28) != 7 && (x >> 28) != 11) return 0;
    U a = (x & 0xfffffff) - 0x86000;
    for (U i = 0; i < 18; i++) if (a == 16416 * i) return 1u << i;
    return 0;
}
static U take(BootOps *o, U k) {
    U a = o->alloc(13168), bit = index59(a);
    if (!bit || (bit & C->used)) return 0;
    C->used |= bit; C->raw[k] = a; return ((((a) & 0xfffffffu) | 0xb0000000u) + 511u) & ~511u;
}
static void drop(BootOps *o, U k) {
    U a = C->raw[k];
    if (a && S[15] != 2) { C->raw[k] = 0; C->used &= ~index59(a); o->release(a); }
}
static U read32(const B *p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((U)p[3] << 24);
}
static U relocate(B *p, U n, U origin, const B *fix, U cnt) {
    U base = (U)p ^ 0xc0000000u, prev = 0;
    for (U i = 0; i < cnt; i++) {
        U rec = read32(fix + i * 4), off = rec & 0x7fffffff;
        if (off < prev || off > n - 4) return 0;
        U x = read32(p + off) + ((rec >> 31) ? origin - base : base - origin);
        for (U j = 0; j < 4; j++) p[off + j] = x >> (8 * j);
        prev = off + 4;
    }
    for (U i = 0; i < n; i += 16) (void)*(volatile U *)(base + i);
    return diff((void *)p, n) ? 0 : base;
}

/* Generic unsigned E3M2 v3 loader (supports up to 16,384 B via 32nd-sector tail read). */
static U load_e3m2(BootOps *o, U slot_k, const char *name, U expect_kind,
                   U *init_off_out, U *ws_out, U *img_bytes_out) {
    B *image = (B *)take(o, slot_k);
    if (!image) return 0;
    U total = o->fetch(name, (U)image);
    if (total < E3M2_HDR || total > 16384) return 0;
    B *buf = (B *)S[2];
    if (total > 15872) {
        U *q = (U *)((U)C + 1024); B *tail = (B *)C + 1536;
        q[1] = 3; q[2] = S[5]; q[3] = 31; q[4] = 1; q[5] = (U)tail;
        S[3] = 1; S[16] = (U)tail; S[17] = 512; S[15] = 1;
        U rc = o->read(q);
        if (S[15] == 2) return 0;
        S[15] = 0; if (rc || q[8] != 1) return 0;
        for (U i = 0; i < 15872; i++) buf[i] = image[i];
        for (U i = 15872; i < total; i++) buf[i] = tail[i - 15872];
    } else {
        for (U i = 0; i < total; i++) buf[i] = image[i];
    }
    U magic = read32(buf), fmt_hdr = read32(buf + 4), kind_maj = read32(buf + 8);
    U min_res = read32(buf + 12), n = read32(buf + 24), ws = read32(buf + 28);
    U off = read32(buf + 32), origin = read32(buf + 36), count = read32(buf + 40);
    U min_h = read32(buf + 44), max_h = read32(buf + 48), res2 = read32(buf + 52);
    if (magic != E3M2_MAGIC || fmt_hdr != 0x00380003u ||
        (kind_maj & 0xffffu) != expect_kind || (kind_maj >> 16) != 1u ||
        (min_res & 0xffffu) > 1u || (min_res >> 16) || res2 ||
        !n || n > 15872 || (n & 3) || off >= n || count > n / 4 ||
        HOST_VER < min_h || HOST_VER > max_h || total != E3M2_HDR + n + 4 * count)
        return 0;
    for (U i = 0; i < n; i++) image[i] = buf[E3M2_HDR + i];
    U base = relocate(image, n, origin, buf + E3M2_HDR + n, count);
    if (!base) return 0;
    *init_off_out = off;
    *ws_out = ws;
    *img_bytes_out = n;
    return base;
}

U host_start(BootOps *o) {
    for (U i = 0; i < 1536; i++) ((volatile B *)C)[i] = 0;
    C->used = index59(S[18]) | index59(S[19]);
    C->host = (HostV1){ sizeof(HostV1), 1, 1, 1, service };
    BR->ticket = ticket; BR->stored = stored; BR->reset = reset;
    BR->bind = bind; BR->claim = claim; BR->end = end;
    BR->prepare = prepare; BR->row = row;

    /* 1. Load E3BODY.MOD (E3M2 v3, kind=4): init_offset = _trial_init, workspace_bytes = _trial_canary offset */
    U body_init = 0, body_canary = 0, body_n = 0;
    U body = load_e3m2(o, 0, "E3BODY  MOD", 4, &body_init, &body_canary, &body_n);
    if (!body || body_canary >= body_n ||
        ((U (*)(void))(body + body_canary))() != 0x41325452u ||
        ((U (*)(void))(body + body_init))())
        goto fail;

    /* 2. Load E3DV2.MOD (E3M2 v3, kind=2) */
    U dv_init = 0, dv_ws = 0, dv_n = 0;
    U dv = load_e3m2(o, 3, "E3DV2   MOD", 2, &dv_init, &dv_ws, &dv_n);
    if (!dv || dv_ws > 64) { drop(o, 3); goto fail; }
    Slot *s = C->slot + 1;
    s->m.struct_bytes = sizeof s->m;
    if (((E300ModuleInit)(dv + dv_init))(&C->host, s->ws, dv_ws, &s->m) ||
        s->m.struct_bytes != sizeof s->m || s->m.abi_major != 1 ||
        s->m.abi_minor != 1 || s->m.features != 1 || (U)s->m.event - dv >= dv_n) {
        drop(o, 3); goto fail;
    }
    BR->dv = 1;
    if (S[15] == 2 || S[6] == 0x85) goto fail;
    BR->overclock = C->slot[1].ws[15];
    return body;
fail:
    for (U k = 0; k < 4; k++) drop(o, k);
    return 0;
}
