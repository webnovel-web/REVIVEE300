/* Open-source bitmap font generator for DV2D73-A (FreeType2).
 *
 * Generates:
 *   - DVFONT.DAT    (1,920 B: 16 Korean captions + 95 ASCII 6x8 glyphs)
 *   - jp_captions.h (16 Japanese 13px 1-bit captions)
 *   - drive_font.h  (64 DRIVE preset label glyphs, chars 32..95)
 *
 * Build:
 *   gcc -O2 -Wall gen_open_fonts.c $(pkg-config --cflags --libs freetype2) -o gen_open_fonts
 * Usage:
 *   ./gen_open_fonts <NotoSansKR.ttf> <DroidSansFallbackFull.ttf> <NotoSansMono-Regular.ttf> <NotoSansMono-Bold.ttf> <out_dir>
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ft2build.h>
#include FT_FREETYPE_H

static uint32_t utf8_next(const char **p) {
    const unsigned char *s = (const unsigned char *)*p;
    if (!*s) return 0;
    if (s[0] < 0x80) { *p += 1; return s[0]; }
    if ((s[0] & 0xE0) == 0xC0) { *p += 2; return ((s[0] & 0x1F) << 6) | (s[1] & 0x3F); }
    if ((s[0] & 0xF0) == 0xE0) { *p += 3; return ((s[0] & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); }
    *p += 4;
    return ((s[0] & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
}

static int render_label(FT_Face face, int px, const char *utf8, int baseline,
                        uint8_t *out_bits, int *out_w) {
    FT_Set_Pixel_Sizes(face, 0, px);
    uint8_t canvas[13][256];
    memset(canvas, 0, sizeof(canvas));
    int pen_x = 0, max_x = 0;
    const char *p = utf8;
    uint32_t cp;
    while ((cp = utf8_next(&p)) != 0) {
        if (FT_Load_Char(face, cp, FT_LOAD_RENDER | FT_LOAD_TARGET_MONO) != 0) return -1;
        FT_GlyphSlot g = face->glyph;
        FT_Bitmap *bm = &g->bitmap;
        int gx = pen_x + g->bitmap_left;
        int gy = baseline - g->bitmap_top;
        for (unsigned r = 0; r < bm->rows; r++) {
            int y = gy + (int)r;
            if (y < 0 || y >= 13) continue;
            for (unsigned c = 0; c < bm->width; c++) {
                int x = gx + (int)c;
                if (x < 0 || x >= 256) continue;
                uint8_t byte = bm->buffer[r * bm->pitch + (c >> 3)];
                if (byte & (0x80 >> (c & 7))) {
                    canvas[y][x] = 1;
                    if (x + 1 > max_x) max_x = x + 1;
                }
            }
        }
        pen_x += (int)(g->advance.x >> 6);
        if (pen_x > max_x) max_x = pen_x;
    }
    int w = ((max_x + 7) / 8) * 8;
    if (w < 8) w = 8;
    int stride = w / 8;
    memset(out_bits, 0, stride * 13);
    for (int y = 0; y < 13; y++) {
        for (int x = 0; x < w; x++) {
            if (canvas[y][x]) out_bits[y * stride + (x >> 3)] |= (0x80 >> (x & 7));
        }
    }
    *out_w = w;
    return stride * 13;
}

int main(int argc, char **argv) {
    if (argc != 6) {
        fprintf(stderr, "Usage: %s <NotoSansKR.ttf> <DroidSansFallbackFull.ttf> <NotoSansMono-Regular.ttf> <NotoSansMono-Bold.ttf> <out_dir>\n", argv[0]);
        return 1;
    }
    FT_Library lib;
    if (FT_Init_FreeType(&lib)) { fprintf(stderr, "FT_Init failed\n"); return 1; }

    FT_Face f_ko, f_ja, f_mono, f_bold;
    if (FT_New_Face(lib, argv[1], 0, &f_ko))   { fprintf(stderr, "Failed to open KO font: %s\n", argv[1]); return 1; }
    if (FT_New_Face(lib, argv[2], 0, &f_ja))   { fprintf(stderr, "Failed to open JA font: %s\n", argv[2]); return 1; }
    if (FT_New_Face(lib, argv[3], 0, &f_mono)) { fprintf(stderr, "Failed to open Mono font: %s\n", argv[3]); return 1; }
    if (FT_New_Face(lib, argv[4], 0, &f_bold)) { fprintf(stderr, "Failed to open Mono Bold font: %s\n", argv[4]); return 1; }

    const char *out_dir = argv[5];
    char path[1024];

    const char *ko_labels[16] = {
        "프리셋 및 현상","카테고리","프리셋","그레인",
        "컬러필름","흑백필름","디지털","기타",
        "없음","약함","중간","강함",
        "현상 중","현상 오류","프리셋 없음","완료"
    };
    uint8_t ko_buf[2048];
    uint16_t ko_off[17];
    uint8_t ko_wid[16];
    int pos = 0;
    for (int i = 0; i < 16; i++) {
        ko_off[i] = (uint16_t)pos;
        int w = 0;
        int n = render_label(f_ko, 13, ko_labels[i], 11, ko_buf + pos, &w);
        if (n < 0) return 1;
        ko_wid[i] = (uint8_t)w;
        pos += n;
    }
    ko_off[16] = (uint16_t)pos;
    if (50 + pos + 95 * 6 > 1920) { fprintf(stderr, "DVFONT.DAT overflow\n"); return 1; }

    uint8_t dvfont[1920];
    memset(dvfont, 0, sizeof(dvfont));
    for (int i = 0; i < 17; i++) {
        dvfont[2 * i] = ko_off[i] & 0xFF;
        dvfont[2 * i + 1] = ko_off[i] >> 8;
    }
    memcpy(dvfont + 34, ko_wid, 16);
    memcpy(dvfont + 50, ko_buf, pos);

    FT_Set_Pixel_Sizes(f_mono, 0, 9);
    int apos = 50 + pos;
    for (int ch = 32; ch <= 126; ch++) {
        uint8_t rows[8] = {0};
        if (ch != 32) {
            if (FT_Load_Char(f_mono, ch, FT_LOAD_RENDER | FT_LOAD_TARGET_MONO) != 0) return 1;
            FT_GlyphSlot g = f_mono->glyph;
            FT_Bitmap *bm = &g->bitmap;
            int gx = g->bitmap_left < 0 ? 0 : g->bitmap_left;
            int gy = 7 - g->bitmap_top;
            if (gy < 0) gy = 0;
            for (unsigned r = 0; r < bm->rows; r++) {
                int y = gy + (int)r;
                if (y < 0 || y >= 8) continue;
                for (unsigned c = 0; c < bm->width; c++) {
                    int x = gx + (int)c;
                    if (x < 0 || x >= 6) continue;
                    uint8_t byte = bm->buffer[r * bm->pitch + (c >> 3)];
                    if (byte & (0x80 >> (c & 7))) rows[y] |= (1u << (5 - x));
                }
            }
        }
        for (int j = 0; j < 8; j += 4) {
            uint32_t word = 0;
            for (int k = 0; k < 4; k++) word |= ((uint32_t)(rows[j + k] & 0x3F)) << (6 * k);
            dvfont[apos++] = word & 0xFF;
            dvfont[apos++] = (word >> 8) & 0xFF;
            dvfont[apos++] = (word >> 16) & 0xFF;
        }
    }
    snprintf(path, sizeof(path), "%s/DVFONT.DAT", out_dir);
    FILE *fp = fopen(path, "wb");
    fwrite(dvfont, 1, 1920, fp);
    fclose(fp);

    const char *ja_labels[16] = {
        "プリセット現像","カテゴリ","プリセット","粒状",
        "カラー","モノクロ","デジタル","その他",
        "なし","弱","中","強",
        "現像中","現像エラー","プリセットなし","完了"
    };
    uint8_t ja_buf[4096];
    uint16_t ja_off[16];
    uint8_t ja_wid[16];
    int jpos = 0;
    for (int i = 0; i < 16; i++) {
        ja_off[i] = (uint16_t)jpos;
        int w = 0;
        int n = render_label(f_ja, 13, ja_labels[i], 11, ja_buf + jpos, &w);
        if (n < 0) return 1;
        ja_wid[i] = (uint8_t)w;
        jpos += n;
    }
    snprintf(path, sizeof(path), "%s/jp_captions.h", out_dir);
    fp = fopen(path, "w");
    fprintf(fp, "/* Open-source Japanese 13px 1-bit captions rasterized from DroidSansFallbackFull.ttf (Apache-2.0). */\n");
    fprintf(fp, "static const H JP_OFF[16]={");
    for (int i = 0; i < 16; i++) fprintf(fp, "%u%s", ja_off[i], i < 15 ? "," : "");
    fprintf(fp, "};\nstatic const B JP_WID[16]={");
    for (int i = 0; i < 16; i++) fprintf(fp, "%u%s", ja_wid[i], i < 15 ? "," : "");
    fprintf(fp, "};\nstatic const B JP_BITS[%d]={\n", jpos);
    for (int i = 0; i < jpos; i++) fprintf(fp, "%u%s%s", ja_buf[i], i < jpos - 1 ? "," : "", (i % 24 == 23) ? "\n" : "");
    fprintf(fp, "\n};\n");
    fclose(fp);

    FT_Set_Pixel_Sizes(f_bold, 0, 12);
    snprintf(path, sizeof(path), "%s/drive_font.h", out_dir);
    fp = fopen(path, "w");
    fprintf(fp, "/* Open-source DRIVE preset font rasterized from NotoSansMono-Bold.ttf (SIL OFL 1.1).\n");
    fprintf(fp, "   Characters 32..95: width (<=8), then GLYPH_ROWS rows, leftmost pixel in bit 7. */\n");
    fprintf(fp, "enum {GLYPH_ROWS=13};\nstatic const B letters[64][1+GLYPH_ROWS]={\n");
    for (int ch = 32; ch <= 95; ch++) {
        uint8_t rows[13] = {0};
        int w = 3;
        if (ch != 32) {
            if (FT_Load_Char(f_bold, ch, FT_LOAD_RENDER | FT_LOAD_TARGET_MONO) != 0) return 1;
            FT_GlyphSlot g = f_bold->glyph;
            FT_Bitmap *bm = &g->bitmap;
            int min_x = 999, max_x = -1;
            int gy = 10 - g->bitmap_top;
            if (gy < 0) gy = 0;
            for (unsigned r = 0; r < bm->rows; r++) {
                int y = gy + (int)r;
                if (y < 0 || y >= 13) continue;
                for (unsigned c = 0; c < bm->width; c++) {
                    uint8_t byte = bm->buffer[r * bm->pitch + (c >> 3)];
                    if (byte & (0x80 >> (c & 7))) {
                        if ((int)c < min_x) min_x = (int)c;
                        if ((int)c > max_x) max_x = (int)c;
                    }
                }
            }
            if (max_x >= min_x) {
                w = max_x - min_x + 1;
                if (w > 8) w = 8;
                for (unsigned r = 0; r < bm->rows; r++) {
                    int y = gy + (int)r;
                    if (y < 0 || y >= 13) continue;
                    for (int x = 0; x < w; x++) {
                        int c = min_x + x;
                        uint8_t byte = bm->buffer[r * bm->pitch + (c >> 3)];
                        if (byte & (0x80 >> (c & 7))) rows[y] |= (0x80 >> x);
                    }
                }
            }
        }
        fprintf(fp, " {%d", w);
        for (int y = 0; y < 13; y++) fprintf(fp, ",%u", rows[y]);
        fprintf(fp, "}, /* %s */\n", ch == 32 ? "space" : (ch == 92 ? "backslash" : (char[2]){(char)ch, 0}));
    }
    fprintf(fp, "};\n");
    fclose(fp);
    printf("Generated DVFONT.DAT, jp_captions.h, drive_font.h in %s\n", out_dir);
    return 0;
}
