#include "nelva/gfx/canvas.h"
#include "nelva/ui/font.h"
#include <string.h>

void nelva_canvas_init(nelva_canvas_t *c, u32 *pixels, u32 width, u32 height) {
    c->pixels = pixels;
    c->width  = width;
    c->height = height;
    c->stride = width; 
}

void nelva_canvas_clear(nelva_canvas_t *c, u32 color) {
    for (u32 y = 0; y < c->height; y++) {
        u32 *row = c->pixels + (y * c->stride);
        for (u32 x = 0; x < c->width; x++) {
            row[x] = color;
        }
    }
}

void nelva_canvas_fill_rect(nelva_canvas_t *c, i32 x, i32 y, i32 w, i32 h, u32 color) {
    i32 x0 = x < 0 ? 0 : x;
    i32 y0 = y < 0 ? 0 : y;
    i32 x1 = (x + w) > (i32)c->width ? (i32)c->width : (x + w);
    i32 y1 = (y + h) > (i32)c->height ? (i32)c->height : (y + h);

    for (i32 j = y0; j < y1; j++) {
        u32 *row = c->pixels + (j * c->stride);
        for (i32 i = x0; i < x1; i++) {
            row[i] = color;
        }
    }
}

void nelva_canvas_stroke_rect(nelva_canvas_t *c, i32 x, i32 y, i32 w, i32 h, u32 color, i32 t) {
    nelva_canvas_fill_rect(c, x, y, w, t, color);             /* Top */
    nelva_canvas_fill_rect(c, x, y + h - t, w, t, color);     /* Bottom */
    nelva_canvas_fill_rect(c, x, y, t, h, color);             /* Left */
    nelva_canvas_fill_rect(c, x + w - t, y, t, h, color);     /* Right */
}

void nelva_canvas_draw_text(nelva_canvas_t *c, i32 x, i32 y, const char *text, u32 color) {
    i32 cx = x;
    for (const char *p = text; *p; p++) {
        u8 ch = (u8)*p;
        if (ch < 0x20 || ch > 0x7E) ch = '?';
        const u8 *glyph = nelva_font8x16[ch - 0x20];
        
        for (i32 row = 0; row < 16; row++) {
            u8 bits = glyph[row];
            for (i32 col = 0; col < 8; col++) {
                if (bits & (0x80 >> col)) {
                    i32 px = cx + col;
                    i32 py = y + row;
                    if (px >= 0 && px < (i32)c->width && py >= 0 && py < (i32)c->height) {
                        c->pixels[py * (i32)c->stride + px] = color;
                    }
                }
            }
        }
        cx += 8;
    }
}