#define TEXLOADER_BUILD
#include "texloader.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ends_with_ci(const char *s, const char *ext) {
    size_t ls = strlen(s), le = strlen(ext);
    if (ls < le) return 0;
    const char *p = s + (ls - le);
    for (size_t i = 0; i < le; ++i) {
        if (tolower((unsigned char)p[i]) != tolower((unsigned char)ext[i])) return 0;
    }
    return 1;
}

static uint16_t rd_u16_le(const uint8_t *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int load_bmp(FILE *f, TexRgba *out) {
    uint8_t hdr[54];
    if (fread(hdr, 1, 54, f) != 54) return 0;
    if (hdr[0] != 'B' || hdr[1] != 'M') return 0;

    uint32_t data_offset = rd_u32_le(hdr + 10);
    int32_t w = (int32_t)rd_u32_le(hdr + 18);
    int32_t h = (int32_t)rd_u32_le(hdr + 22);
    uint16_t bpp = rd_u16_le(hdr + 28);
    uint32_t comp = rd_u32_le(hdr + 30);

    if (w <= 0 || h == 0 || comp != 0 || (bpp != 24 && bpp != 32)) return 0;
    int flip_y = (h > 0);
    int32_t abs_h = h > 0 ? h : -h;

    uint8_t *rgba = (uint8_t *)malloc((size_t)w * (size_t)abs_h * 4);
    if (!rgba) return 0;

    size_t row_bytes = ((size_t)w * (bpp / 8) + 3u) & ~3u;
    uint8_t *row = (uint8_t *)malloc(row_bytes);
    if (!row) { free(rgba); return 0; }

    if (fseek(f, (long)data_offset, SEEK_SET) != 0) {
        free(row); free(rgba); return 0;
    }

    for (int32_t y = 0; y < abs_h; ++y) {
        if (fread(row, 1, row_bytes, f) != row_bytes) {
            free(row); free(rgba); return 0;
        }
        int32_t dst_y = flip_y ? (abs_h - 1 - y) : y;
        for (int32_t x = 0; x < w; ++x) {
            size_t si = (size_t)x * (bpp / 8);
            size_t di = ((size_t)dst_y * (size_t)w + (size_t)x) * 4;
            rgba[di + 0] = row[si + 2];
            rgba[di + 1] = row[si + 1];
            rgba[di + 2] = row[si + 0];
            rgba[di + 3] = (bpp == 32) ? row[si + 3] : 255;
        }
    }

    free(row);
    out->pixels = rgba;
    out->width = w;
    out->height = abs_h;
    return 1;
}

static int load_tga(FILE *f, TexRgba *out) {
    uint8_t hdr[18];
    if (fread(hdr, 1, 18, f) != 18) return 0;

    uint8_t id_len = hdr[0];
    uint8_t type = hdr[2];
    int32_t w = rd_u16_le(hdr + 12);
    int32_t h = rd_u16_le(hdr + 14);
    uint8_t bpp = hdr[16];
    uint8_t desc = hdr[17];

    if (type != 2 || w <= 0 || h <= 0 || (bpp != 24 && bpp != 32)) return 0;
    if (id_len && fseek(f, id_len, SEEK_CUR) != 0) return 0;

    int top_origin = (desc & 0x20) != 0;
    size_t px_bytes = (size_t)w * (size_t)h * (bpp / 8);
    uint8_t *buf = (uint8_t *)malloc(px_bytes);
    uint8_t *rgba = (uint8_t *)malloc((size_t)w * (size_t)h * 4);
    if (!buf || !rgba) { free(buf); free(rgba); return 0; }

    if (fread(buf, 1, px_bytes, f) != px_bytes) {
        free(buf); free(rgba); return 0;
    }

    for (int32_t y = 0; y < h; ++y) {
        int32_t dst_y = top_origin ? (h - 1 - y) : y;
        for (int32_t x = 0; x < w; ++x) {
            size_t si = ((size_t)y * (size_t)w + (size_t)x) * (bpp / 8);
            size_t di = ((size_t)dst_y * (size_t)w + (size_t)x) * 4;
            rgba[di + 0] = buf[si + 2];
            rgba[di + 1] = buf[si + 1];
            rgba[di + 2] = buf[si + 0];
            rgba[di + 3] = (bpp == 32) ? buf[si + 3] : 255;
        }
    }

    free(buf);
    out->pixels = rgba;
    out->width = w;
    out->height = h;
    return 1;
}

static int load_ppm_p6(FILE *f, TexRgba *out) {
    char magic[4] = {0};
    if (fscanf(f, "%3s", magic) != 1 || strcmp(magic, "P6") != 0) return 0;

    int w = 0, h = 0, maxval = 0;
    int c;
    while ((c = fgetc(f)) != EOF) {
        if (isspace(c)) continue;
        if (c == '#') {
            while ((c = fgetc(f)) != EOF && c != '\n') {}
            continue;
        }
        ungetc(c, f);
        if (w == 0) { if (fscanf(f, "%d", &w) != 1) return 0; }
        else if (h == 0) { if (fscanf(f, "%d", &h) != 1) return 0; }
        else { if (fscanf(f, "%d", &maxval) != 1) return 0; break; }
    }
    fgetc(f); /* один розділювач після maxval */

    if (w <= 0 || h <= 0 || maxval <= 0) return 0;
    size_t rgb_sz = (size_t)w * (size_t)h * 3;
    uint8_t *rgb = (uint8_t *)malloc(rgb_sz);
    uint8_t *rgba = (uint8_t *)malloc((size_t)w * (size_t)h * 4);
    if (!rgb || !rgba) { free(rgb); free(rgba); return 0; }

    if (fread(rgb, 1, rgb_sz, f) != rgb_sz) {
        free(rgb); free(rgba); return 0;
    }

    for (size_t i = 0; i < (size_t)w * (size_t)h; ++i) {
        rgba[i * 4 + 0] = (uint8_t)(rgb[i * 3 + 0] * 255 / maxval);
        rgba[i * 4 + 1] = (uint8_t)(rgb[i * 3 + 1] * 255 / maxval);
        rgba[i * 4 + 2] = (uint8_t)(rgb[i * 3 + 2] * 255 / maxval);
        rgba[i * 4 + 3] = 255;
    }

    free(rgb);
    out->pixels = rgba;
    out->width = w;
    out->height = h;
    return 1;
}

static int load_raw16(FILE *f, TexRgba *out) {
    /* Підтримує 16x16 RGBA (1024 B) або 16x16 RGB (768 B) */
    if (fseek(f, 0, SEEK_END) != 0) return 0;
    long sz = ftell(f);
    rewind(f);

    uint8_t *rgba = (uint8_t *)malloc(16 * 16 * 4);
    if (!rgba) return 0;

    if (sz == 16 * 16 * 4) {
        if (fread(rgba, 1, 16 * 16 * 4, f) != 16 * 16 * 4) { free(rgba); return 0; }
    } else if (sz == 16 * 16 * 3) {
        uint8_t rgb[16 * 16 * 3];
        if (fread(rgb, 1, sizeof(rgb), f) != sizeof(rgb)) { free(rgba); return 0; }
        for (int i = 0; i < 16 * 16; ++i) {
            rgba[i * 4 + 0] = rgb[i * 3 + 0];
            rgba[i * 4 + 1] = rgb[i * 3 + 1];
            rgba[i * 4 + 2] = rgb[i * 3 + 2];
            rgba[i * 4 + 3] = 255;
        }
    } else {
        free(rgba);
        return 0;
    }

    out->pixels = rgba;
    out->width = 16;
    out->height = 16;
    return 1;
}

int32_t tex_load_file(const char *path, TexRgba *out_tex) {
    if (!path || !out_tex) return 0;
    out_tex->pixels = NULL;
    out_tex->width = 0;
    out_tex->height = 0;

    FILE *f = fopen(path, "rb");
    if (!f) return 0;

    int ok = 0;
    if (ends_with_ci(path, ".bmp")) ok = load_bmp(f, out_tex);
    else if (ends_with_ci(path, ".tga")) ok = load_tga(f, out_tex);
    else if (ends_with_ci(path, ".ppm")) ok = load_ppm_p6(f, out_tex);
    else if (ends_with_ci(path, ".raw16") || ends_with_ci(path, ".bin")) ok = load_raw16(f, out_tex);

    fclose(f);
    return ok ? 1 : 0;
}

int32_t tex_gen_16x16(int32_t kind, TexRgba *out_tex) {
    if (!out_tex) return 0;
    uint8_t *rgba = (uint8_t *)malloc(16 * 16 * 4);
    if (!rgba) return 0;

    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            uint8_t r = 128, g = 128, b = 128;
            if (kind == 0) { /* асфальт */
                int n = ((x * 73856093) ^ (y * 19349663)) & 15;
                r = (uint8_t)(42 + n); g = (uint8_t)(44 + n); b = (uint8_t)(50 + n);
            } else if (kind == 1) { /* тротуар */
                int seam = (x == 0 || y == 0 || x == 8 || y == 8) ? -22 : 0;
                r = (uint8_t)(135 + seam); g = (uint8_t)(140 + seam); b = (uint8_t)(148 + seam);
            } else if (kind == 2) { /* трава */
                int n = ((x * 13 + y * 29) & 15);
                r = (uint8_t)(40 + n); g = (uint8_t)(128 + n * 2); b = (uint8_t)(52 + n);
            } else { /* фасад з вікнами */
                int win = (x >= 3 && x <= 5 && y >= 4 && y <= 7) || (x >= 10 && x <= 12 && y >= 4 && y <= 7);
                r = win ? 190 : 95; g = win ? 220 : 102; b = win ? 245 : 118;
            }
            size_t i = ((size_t)y * 16 + (size_t)x) * 4;
            rgba[i + 0] = r; rgba[i + 1] = g; rgba[i + 2] = b; rgba[i + 3] = 255;
        }
    }

    out_tex->pixels = rgba;
    out_tex->width = 16;
    out_tex->height = 16;
    return 1;
}

void tex_free(TexRgba *tex) {
    if (!tex) return;
    free(tex->pixels);
    tex->pixels = NULL;
    tex->width = 0;
    tex->height = 0;
}


int32_t tex_gen_road_1_5(TexRgba *out_tex) {
    if (!out_tex) return 0;
    const int w = 16;
    const int h = 24; /* 16 : 24 = 1 : 1.5 */
    uint8_t *rgba = (uint8_t *)malloc((size_t)w * (size_t)h * 4);
    if (!rgba) return 0;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint32_t n = ((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u) & 15u;
            size_t i = ((size_t)y * (size_t)w + (size_t)x) * 4;
            rgba[i + 0] = (uint8_t)(40 + n);
            rgba[i + 1] = (uint8_t)(42 + n);
            rgba[i + 2] = (uint8_t)(48 + n);
            rgba[i + 3] = 255;
        }
    }
    out_tex->pixels = rgba;
    out_tex->width = w;
    out_tex->height = h;
    return 1;
}

int32_t tex_gen_marking_line(int32_t length, TexRgba *out_tex) {
    if (!out_tex || length <= 0) return 0;
    const int w = 16;
    uint8_t *rgba = (uint8_t *)malloc((size_t)w * (size_t)length * 4);
    if (!rgba) return 0;

    int dash_period = length / 2;
    if (dash_period < 4) dash_period = length;

    for (int y = 0; y < length; ++y) {
        int in_dash = (y % dash_period) < (dash_period / 2);
        for (int x = 0; x < w; ++x) {
            int in_stripe = (x >= 6 && x <= 9);
            uint8_t alpha = (in_dash && in_stripe) ? 255 : 0;
            size_t i = ((size_t)y * (size_t)w + (size_t)x) * 4;
            rgba[i + 0] = 238;
            rgba[i + 1] = 205;
            rgba[i + 2] = 56;
            rgba[i + 3] = alpha;
        }
    }
    out_tex->pixels = rgba;
    out_tex->width = w;
    out_tex->height = length;
    return 1;
}