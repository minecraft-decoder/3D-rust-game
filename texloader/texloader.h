#ifndef TEXLOADER_H
#define TEXLOADER_H

#include <stdint.h>

#ifdef _WIN32
    #ifdef TEXLOADER_BUILD
        #define TEX_API __declspec(dllexport)
    #else
        #define TEX_API __declspec(dllimport)
    #endif
#else
    #define TEX_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TexRgba {
    uint8_t *pixels; /* width * height * 4 (RGBA8), виділяється через malloc */
    int32_t width;
    int32_t height;
} TexRgba;

/* Завантажує BMP, TGA, PPM (P6) або сирий 16x16 RGBA/RGB (.raw16 / .bin) */
TEX_API int32_t tex_load_file(const char *path, TexRgba *out_tex);

/* Генерує процедурну 16x16 RGBA текстуру (0=асфальт, 1=тротуар, 2=трава, 3=фасад) */
TEX_API int32_t tex_gen_16x16(int32_t kind, TexRgba *out_tex);
TEX_API int32_t tex_gen_road_1_5(TexRgba *out_tex);           /* 16x24 (пропорція 1:1.5) */
TEX_API int32_t tex_gen_marking_line(int32_t length, TexRgba *out_tex); /* 16 x length з альфою */
/* Звільняє буфер, виділений плагіном */
TEX_API void tex_free(TexRgba *tex);

#ifdef __cplusplus
}
#endif

#endif