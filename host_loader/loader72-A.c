/* DV2D72-A unsigned E3M2 v3 ROM resident loader (replaces DV2D62 hardcoded loader.c).
   Zero hardcoded SHA-256, sizes, or relocation tables in ROM:
   loads E3MAIN.MOD (E3M2 v3, kind=3, host_version=72) from CF into cam_mem,
   relocates + verifies cache alias, and transfers control to E3MAIN.MOD. */
#include "sha.h"
#include "interface59.h"

#define S ((volatile uint32_t *)0xb00f6d20u)
#define MAGIC 0x33425455u
#define E3M2_MAGIC 0x324d3345u /* "E3M2" */
#define E3M2_HDR   56u
#define HOST_VER   72u

struct boot_io { uint32_t lookup[17], read[20]; };
extern unsigned bc_root(void), bc_alloc(unsigned), bc_lookup(uint32_t *), bc_token(const void *), ml_native_read(uint32_t *);
extern void bc_collect_bridge(void), trial_free(unsigned);
extern int bc_send(unsigned, const void *);

static unsigned index_of(unsigned raw) {
    for (unsigned n = 0; n < 18u; n++)
        if (raw == 0x70086000u + 16416u * n || raw == 0xb0086000u + 16416u * n) return n;
    return 18u;
}

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void bc_post(void) {
    if (S[6] == 0x85u) return;
    if (S[0] && (S[0] != MAGIC || S[1] != 4u)) { if (S[1] == 5u) S[7]++; return; }
    S[0] = MAGIC; S[1] = 1u; S[3] = S[4] = S[5] = S[6] = 0;
    S[8] = 0; S[9] = 0; S[10] = 0x57u; S[11] = MAGIC;
    S[12] = (uintptr_t)(S + 8); S[13] = 16u; S[14] = 0;
    if (bc_send(0x22660ea5u, (const void *)(S + 12)) != 16) { S[6] = 1u; S[1] = 4u; }
}

unsigned bc_collect(void *unused, const uint32_t *w) {
    const uint8_t *e = (const void *)w[0];
    if (e[11] & 0xdeu) return 0;
    const char *want = (const char *)((struct boot_io *)unused)->lookup[4];
    for (unsigned i = 0; i < 11u; i++) if (e[i] != (uint8_t)want[i]) return 0;
    S[3]++;
    S[4] = e[28] | ((unsigned)e[29] << 8) | ((unsigned)e[30] << 16) | ((unsigned)e[31] << 24);
    S[5] = bc_token(w);
    return 0;
}

static unsigned hash(unsigned p, unsigned n, const unsigned char *expected) {
    struct orf_sha sha;
    uint8_t digest[32];
    orf_sha_begin(&sha);
    if (orf_sha_append(&sha, (void *)p, n)) return 0;
    orf_sha_end(&sha, digest);
    for (unsigned i = 0; i < 32u; i++) if (digest[i] != expected[i]) return 0;
    return 1u;
}

static unsigned fetch(const char *name, unsigned base) {
    unsigned root = bc_root();
    if (root == UINT32_MAX || S[15] == 2u || S[6] == 0x85u) return 0;
    S[3] = 0;
    struct boot_io *io = (void *)S[2];
    for (unsigned i = 0; i < sizeof(*io) / 4u; i++) ((uint32_t *)io)[i] = 0;
    io->lookup[0] = S[2]; io->lookup[1] = 1u; io->lookup[2] = root;
    io->lookup[4] = (uintptr_t)name; io->lookup[10] = (uintptr_t)bc_collect_bridge;
    if (bc_lookup(io->lookup) || S[3] != 1u || S[4] > 16384u || !S[4] || !S[5]) return 0;
    unsigned sectors = (S[4] + 511u) / 512u;
    if (sectors == 32u) sectors = 31u;
    io->read[1] = 3u; io->read[2] = S[5]; io->read[4] = sectors; io->read[5] = base;
    S[15] = 1u; S[16] = base; S[17] = 512u * sectors;
    unsigned status = ml_native_read(io->read);
    if (S[15] == 2u) return 0;
    S[15] = 0;
    return (status || io->read[8] != sectors) ? 0 : S[4];
}

static unsigned load(void) {
    unsigned raw = bc_alloc(13168u);
    if (index_of(raw) == 18u) return 3u;
    S[18] = raw; S[2] = (raw & 0xfffffffu) | 0xb0000000u;
    unsigned second = bc_alloc(13168u), idx = index_of(second);
    if (idx == 18u || idx == index_of(raw)) return 5u;
    S[19] = second;

    /* Stage E3MAIN.MOD (E3M2 v3, kind=3, <= 8192 B total) in slot 0 at +512 */
    uint8_t *stg = (uint8_t *)(S[2] + 512u);
    unsigned total = fetch("E3MAIN  MOD", (unsigned)(uintptr_t)stg);
    if (total < E3M2_HDR || total > 8192u) return 4u;

    /* Validate E3M2 v3 header (56 bytes, little-endian) */
    uint32_t magic = rd32(stg);
    uint32_t fmt_hdr = rd32(stg + 4);
    uint32_t kind_maj = rd32(stg + 8);
    uint32_t min_res = rd32(stg + 12);
    uint32_t img = rd32(stg + 24);
    uint32_t init_off = rd32(stg + 32);
    uint32_t origin = rd32(stg + 36);
    uint32_t rcnt = rd32(stg + 40);
    uint32_t min_h = rd32(stg + 44);
    uint32_t max_h = rd32(stg + 48);
    uint32_t res2 = rd32(stg + 52);
    if (magic != E3M2_MAGIC || fmt_hdr != 0x00380003u ||
        kind_maj != 0x00010003u || (min_res & 0xffffu) > 1u || (min_res >> 16) || res2 ||
        !img || (img & 3u) || img > 8192u || init_off >= img || !origin || (origin & 3u) ||
        HOST_VER < min_h || HOST_VER > max_h ||
        rcnt > img / 4u || total != E3M2_HDR + img + 4u * rcnt)
        return 8u;

    unsigned base = (((second & 0xfffffffu) | 0xb0000000u) + 511u) & ~511u;
    uint8_t *code = (uint8_t *)(uintptr_t)base;
    for (unsigned i = 0; i < img; i++) code[i] = stg[E3M2_HDR + i];

    base ^= 0xc0000000u;
    unsigned delta = base - origin, prev = 0;
    const uint8_t *recs = stg + E3M2_HDR + img;
    for (unsigned i = 0; i < rcnt; i++) {
        uint32_t rec = rd32(recs + 4u * i);
        uint32_t off = rec & 0x7fffffffu;
        if (off < prev || off > img - 4u) return 8u;
        uint32_t v = rd32(code + off);
        v = (rec & 0x80000000u) ? (v - delta) : (v + delta);
        for (unsigned j = 0; j < 4u; j++) code[off + j] = (uint8_t)(v >> (8u * j));
        prev = off + 4u;
    }
    __asm__ volatile("" ::: "memory");
    for (unsigned i = 0; i < img / 4u; i++)
        if (((volatile uint32_t *)base)[i] != ((volatile uint32_t *)code)[i]) return 9u;

    BootOps ops = { fetch, bc_alloc, trial_free, hash, ml_native_read };
    base = ((unsigned (*)(BootOps *))(base + init_off))(&ops);
    if (!base) return 10u;
    __asm__ volatile("" ::: "memory");
    for (unsigned i = 0; i < 8192u / 4u; i++) ((uint32_t *)S[2])[i] = 0;
    S[7] = 1u;
    S[20] = base;
    return 0;
}

void bc_worker(void) {
    if (S[0] != MAGIC || S[1] != 1u || S[6] == 0x85u) return;
    S[1] = 2u;
    unsigned rc = load();
    if (S[15] == 2u) { S[1] = 6u; return; }
    if (rc) {
        if (S[19]) trial_free(S[19]);
        if (S[18]) trial_free(S[18]);
        S[2] = S[18] = S[19] = 0;
    }
    if (S[6] == 0x85u) return;
    S[6] = rc; S[1] = rc ? 4u : 5u;
    if (!rc) ((void (*)(void))(S[20] + ((uint32_t *)S[20])[11]))();
}
