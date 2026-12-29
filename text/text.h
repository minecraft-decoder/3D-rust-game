#ifndef TEXT_SO_H
#define TEXT_SO_H

#include <stdint.h>

#ifdef _WIN32
    #ifdef TEXT_BUILD
        #define TEXT_API __declspec(dllexport)
    #else
        #define TEXT_API __declspec(dllimport)
    #endif
#else
    #define TEXT_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TextGlyph16 {
    uint16_t rows[16]; /* 16 рядків по 16 біт (MSB = лівий піксель) */
} TextGlyph16;

typedef struct TextRgbaBuf {
    uint8_t *pixels; /* width * height * 4 (RGBA8), malloc */
    int32_t width;
    int32_t height;
} TextRgbaBuf;

/* Повертає 16x16 бітмап символу (ASCII + базові символи, fallback на блок/пробіл) */
TEXT_API int32_t text_get_glyph16(uint32_t codepoint, TextGlyph16 *out_glyph);

/* Завантажує опційний атлас 16x16 (16x16 сітка гліфів -> 256x256 BMP/RAW16 RGBA) */
TEXT_API int32_t text_load_atlas16(const char *path);
TEXT_API void text_unload_atlas16(void);

/* Рендерить рядок у RGBA8 текстуру з висотою 16px на гліф + тінь (як у Minecraft) */
TEXT_API int32_t text_render_string16(
    const char *utf8_or_ascii,
    int32_t spacing_px,
    uint32_t fg_rgba,
    uint32_t shadow_rgba,
    uint32_t bg_rgba,
    TextRgbaBuf *out_buf
);

TEXT_API void text_free_buf(TextRgbaBuf *buf);

#ifdef __cplusplus
}
#endif

#endif