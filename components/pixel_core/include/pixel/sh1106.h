#ifndef PIXEL_SH1106_H
#define PIXEL_SH1106_H
#include "pixel/platform.h"

typedef bool (*Sh1106Write)(void *arg, const uint8_t *bytes, size_t count);
typedef struct {
    Sh1106Write write;
    void *arg;
    uint8_t previous[PX_FRAME_BYTES];
    uint8_t valid_pages, offset;
} Sh1106;

bool sh1106_init(Sh1106 *oled, Sh1106Write write, void *arg, uint8_t offset,
                 uint8_t contrast, bool flipped);
bool sh1106_set_contrast(Sh1106 *oled, uint8_t contrast);
bool sh1106_set_orientation(Sh1106 *oled, bool flipped);
bool sh1106_present_page(Sh1106 *oled, const uint8_t frame[PX_FRAME_BYTES], unsigned page);
bool sh1106_present(Sh1106 *oled, const uint8_t frame[PX_FRAME_BYTES]);
#endif

