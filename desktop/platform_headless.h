#ifndef PIXEL_HEADLESS_H
#define PIXEL_HEADLESS_H
#include "pixel/engine.h"
typedef struct {
    uint64_t clock;
    RawInput input;
    uint8_t frame[PX_FRAME_BYTES], record[PX_SAVE_BYTES];
    unsigned frames, writes, messages, display_changes;
    uint8_t contrast;
    bool flipped, has_record, fail_write, fail_display, display_busy, display_offline;
} Headless;
extern const PlatformOps headless_ops;
void headless_init(Headless *host);
void headless_advance(Headless *host,Engine *engine,uint64_t duration);
#endif

