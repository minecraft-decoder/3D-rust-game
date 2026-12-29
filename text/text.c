#define TEXT_BUILD
#include "text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Опційний зовнішній атлас 256x256 (16x16 гліфів по 16x16 пікселів, RGBA8) */
static uint8_t *g_atlas_rgba = NULL;
static int32_t g_atlas_w = 0;
static int32_t g_atlas_h = 0;

/* Базовий 8-рядковий патерн, який масштабується у 16x16 (2x по X і Y) */
static void expand_8x8_to_16x16(const uint8_t src[8], uint16_t dst[16]) {
    for (int y = 0; y < 8; ++y) {
        uint16_t row16 = 0;
        uint8_t b = src[y];
        for (int x = 0; x < 8; ++x) {
            if (b & (uint8_t)(0x80u >> x)) {
                int dx = x * 2;
                row16 |= (uint16_t)(0x8000u >> dx);
                row16 |= (uint16_t)(0x8000u >> (dx + 1));
            }
        }
        dst[y * 2 + 0] = row16;
        dst[y * 2 + 1] = row16;
    }
}

static void builtin_glyph16(uint32_t cp, TextGlyph16 *out) {
    memset(out, 0, sizeof(*out));

    static const uint8_t G_SPACE[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    static const uint8_t G_COLON[8] = {0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0x00};
    static const uint8_t G_DOT[8]   = {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00};
    static const uint8_t G_SLASH[8] = {0x02, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x40, 0x00};
    static const uint8_t G_MINUS[8] = {0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00};
    static const uint8_t G_PCT[8]   = {0x62, 0x64, 0x08, 0x10, 0x26, 0x46, 0x00, 0x00};

    static const uint8_t G_DIGITS[10][8] = {
        {0x3C, 0x66, 0x6E, 0x76, 0x66, 0x66, 0x3C, 0x00}, /* 0 */
        {0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00}, /* 1 */
        {0x3C, 0x66, 0x06, 0x1C, 0x30, 0x60, 0x7E, 0x00}, /* 2 */
        {0x7E, 0x0C, 0x18, 0x1C, 0x06, 0x66, 0x3C, 0x00}, /* 3 */
        {0x0C, 0x1C, 0x3C, 0x6C, 0x7E, 0x0C, 0x0C, 0x00}, /* 4 */
        {0x7E, 0x60, 0x7C, 0x06, 0x06, 0x66, 0x3C, 0x00}, /* 5 */
        {0x3C, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x3C, 0x00}, /* 6 */
        {0x7E, 0x06, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x00}, /* 7 */
        {0x3C, 0x66, 0x66, 0x3C, 0x66, 0x66, 0x3C, 0x00}, /* 8 */
        {0x3C, 0x66, 0x66, 0x3E, 0x06, 0x0C, 0x38, 0x00}, /* 9 */
    };

    const uint8_t *src = G_SPACE;
    switch (cp) {
        case ' ': src = G_SPACE; break;
        case ':': src = G_COLON; break;
        case '.': src = G_DOT; break;
        case '/': src = G_SLASH; break;
        case '-': src = G_MINUS; break;
        case '%': src = G_PCT; break;
        case '0': case '1': case '2': case '3': case '4':
        case '5': case '6': case '7': case '8': case '9':
            src = G_DIGITS[cp - '0'];
            break;
        case 'A': case 'a': { static const uint8_t g[8]={0x18,0x3C,0x66,0x7E,0x66,0x66,0x66,0x00}; src=g; break; }
        case 'B': case 'b': { static const uint8_t g[8]={0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00}; src=g; break; }
        case 'C': case 'c': { static const uint8_t g[8]={0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00}; src=g; break; }
        case 'D': case 'd': { static const uint8_t g[8]={0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00}; src=g; break; }
        case 'E': case 'e': { static const uint8_t g[8]={0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0x00}; src=g; break; }
        case 'F': case 'f': { static const uint8_t g[8]={0x7E,0x60,0x60,0x78,0x60,0x60,0x60,0x00}; src=g; break; }
        case 'G': case 'g': { static const uint8_t g[8]={0x3C,0x66,0x60,0x6E,0x66,0x66,0x3E,0x00}; src=g; break; }
        case 'H': case 'h': { static const uint8_t g[8]={0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00}; src=g; break; }
        case 'I': case 'i': { static const uint8_t g[8]={0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}; src=g; break; }
        case 'L': case 'l': { static const uint8_t g[8]={0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00}; src=g; break; }
        case 'M': case 'm': { static const uint8_t g[8]={0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00}; src=g; break; }
        case 'N': case 'n': { static const uint8_t g[8]={0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00}; src=g; break; }
        case 'O': case 'o': { static const uint8_t g[8]={0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}; src=g; break; }
        case 'P': case 'p': { static const uint8_t g[8]={0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00}; src=g; break; }
        case 'R': case 'r': { static const uint8_t g[8]={0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0x00}; src=g; break; }
        case 'S': case 's': { static const uint8_t g[8]={0x3E,0x60,0x60,0x3C,0x06,0x06,0x7C,0x00}; src=g; break; }
        case 'T': case 't': { static const uint8_t g[8]={0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00}; src=g; break; }
        case 'U': case 'u': { static const uint8_t g[8]={0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}; src=g; break; }
        case 'V': case 'v': { static const uint8_t g[8]={0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00}; src=g; break; }
        case 'W': case 'w': { static const uint8_t g[8]={0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00}; src=g; break; }
        case 'X': case 'x': { static const uint8_t g[8]={0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00}; src=g; break; }
        case 'Y': case 'y': { static const uint8_t g[8]={0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00}; src=g; break; }
        case 'Z': case 'z': { static const uint8_t g[8]={0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00}; src=g; break; }
        default: {
            for (int r = 0; r < 16; ++r) {
                out->rows[r] = (r == 0 || r == 15) ? 0xFFFEu : 0x8002u;
            }
            return;
        }
    }

    expand_8x8_to_16x16(src, out->rows);
}

int32_t text_get_glyph16(uint32_t codepoint, TextGlyph16 *out_glyph) {
    if (!out_glyph) return 0;
    builtin_glyph16(codepoint, out_glyph);
    return 1;
}

int32_t text_load_atlas16(const char *path) {
    if (!path) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;

    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long sz = ftell(f);
    rewind(f);

    /* Очікуємо сирий 256x256 RGBA8 атлас (16x16 гліфів по 16x16 пікселів) */
    const long expected = 256L * 256L * 4L;
    if (sz != expected) { fclose(f); return 0; }

    uint8_t *buf = (uint8_t *)malloc((size_t)expected);
    if (!buf || fread(buf, 1, (size_t)expected, f) != (size_t)expected) {
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);

    text_unload_atlas16();
    g_atlas_rgba = buf;
    g_atlas_w = 256;
    g_atlas_h = 256;
    return 1;
}

void text_unload_atlas16(void) {
    free(g_atlas_rgba);
    g_atlas_rgba = NULL;
    g_atlas_w = 0;
    g_atlas_h = 0;
}

static void put_px(uint8_t *dst, int w, int h, int x, int y, uint32_t rgba) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    uint8_t a = (uint8_t)(rgba & 0xFFu);
    if (a == 0) return;
    size_t i = ((size_t)y * (size_t)w + (size_t)x) * 4;
    dst[i + 0] = (uint8_t)((rgba >> 24) & 0xFFu);
    dst[i + 1] = (uint8_t)((rgba >> 16) & 0xFFu);
    dst[i + 2] = (uint8_t)((rgba >> 8) & 0xFFu);
    dst[i + 3] = a;
}

int32_t text_render_string16(
    const char *text,
    int32_t spacing_px,
    uint32_t fg_rgba,
    uint32_t shadow_rgba,
    uint32_t bg_rgba,
    TextRgbaBuf *out_buf
) {
    if (!text || !out_buf) return 0;
    size_t len = strlen(text);
    if (len == 0) len = 1;

    const int cell = 16;
    const int pad_x = 4;
    const int pad_y = 2;
    const int shadow_ox = 2;
    const int shadow_oy = 2;
    int sp = spacing_px < 0 ? 0 : spacing_px;

    int w = pad_x * 2 + (int)len * cell + ((int)len - 1) * sp + shadow_ox;
    int h = pad_y * 2 + cell + shadow_oy;

    uint8_t *rgba = (uint8_t *)calloc((size_t)w * (size_t)h * 4, 1);
    if (!rgba) return 0;

    if ((bg_rgba & 0xFFu) != 0) {
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                put_px(rgba, w, h, x, y, bg_rgba);
            }
        }
    }

    for (size_t i = 0; text[i] != '\0'; ++i) {
        uint8_t ch = (uint8_t)text[i];
        int gx = pad_x + (int)i * (cell + sp);
        int gy = pad_y;

        if (g_atlas_rgba && g_atlas_w == 256 && g_atlas_h == 256) {
            int tx = (ch & 0x0F) * 16;
            int ty = (ch >> 4) * 16;
            for (int y = 0; y < 16; ++y) {
                for (int x = 0; x < 16; ++x) {
                    size_t si = ((size_t)(ty + y) * 256u + (size_t)(tx + x)) * 4;
                    uint8_t alpha = g_atlas_rgba[si + 3];
                    if (alpha > 16) {
                        uint32_t sh = (shadow_rgba & 0xFFFFFF00u) | ((uint32_t)alpha * (shadow_rgba & 0xFFu) / 255u);
                        uint32_t fg = (fg_rgba & 0xFFFFFF00u) | ((uint32_t)alpha * (fg_rgba & 0xFFu) / 255u);
                        put_px(rgba, w, h, gx + x + shadow_ox, gy + y + shadow_oy, sh);
                        put_px(rgba, w, h, gx + x, gy + y, fg);
                    }
                }
            }
        } else {
            TextGlyph16 glyph;
            text_get_glyph16(ch, &glyph);
            for (int y = 0; y < 16; ++y) {
                uint16_t row = glyph.rows[y];
                for (int x = 0; x < 16; ++x) {
                    if (row & (uint16_t)(0x8000u >> x)) {
                        put_px(rgba, w, h, gx + x + shadow_ox, gy + y + shadow_oy, shadow_rgba);
                        put_px(rgba, w, h, gx + x, gy + y, fg_rgba);
                    }
                }
            }
        }
    }

    out_buf->pixels = rgba;
    out_buf->width = w;
    out_buf->height = h;
    return 1;
}

void text_free_buf(TextRgbaBuf *buf) {
    if (!buf) return;
    free(buf->pixels);
    buf->pixels = NULL;
    buf->width = 0;
    buf->height = 0;
}