#ifndef PIXEL_RENDER_H
#define PIXEL_RENDER_H
#include "pixel/platform.h"

typedef struct {
    uint8_t pixels[PX_FRAME_BYTES];
    int x0, y0, x1, y1; /* Inclusive lower, exclusive upper. */
} Renderer;
typedef enum { PX_TRANSPARENT, PX_OPAQUE, PX_XOR } SpriteMode;
typedef struct { int16_t x, y; } Camera;

void px_clear(Renderer *r);
void px_clip(Renderer *r, int x, int y, int w, int h);
void px_pixel(Renderer *r, int x, int y, bool on);
bool px_get(const Renderer *r, int x, int y);
void px_invert(Renderer *r, int x, int y);
void px_hline(Renderer *r, int x, int y, int w);
void px_vline(Renderer *r, int x, int y, int h);
void px_line(Renderer *r, int x0, int y0, int x1, int y1);
void px_rect(Renderer *r, int x, int y, int w, int h);
void px_fill(Renderer *r, int x, int y, int w, int h);
void px_circle(Renderer *r, int x, int y, int radius, bool filled);
void px_triangle(Renderer *r, int ax, int ay, int bx, int by, int cx, int cy);
void px_sprite(Renderer *r, int x, int y, int w, int h, const uint8_t *rows, SpriteMode mode);
int px_measure(const char *s);
void px_text(Renderer *r, int x, int y, const char *s);
void px_number(Renderer *r, int x, int y, uint32_t value);
int px_wrap_text(Renderer *r, int x, int y, int width, int lines, const char *text);
static inline int px_screen_x(Camera c, int x) { return x - c.x; }
static inline int px_screen_y(Camera c, int y) { return y - c.y; }
#endif

