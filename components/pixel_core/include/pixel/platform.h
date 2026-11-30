#ifndef PIXEL_PLATFORM_H
#define PIXEL_PLATFORM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { PX_WIDTH = 128, PX_HEIGHT = 64, PX_FRAME_BYTES = 1024 };
enum { PX_L3, PX_R3, PX_START, PX_SELECT, PX_BUTTONS };
enum { PX_LX, PX_LY, PX_RX, PX_RY, PX_AXES };

typedef struct {
    uint16_t axis[PX_AXES];
    uint8_t buttons;
} RawInput;

typedef struct {
    size_t heap_free, heap_min, heap_largest, stack_min;
    uint32_t display_errors, flash_bytes, display_us, display_frame_us;
} PlatformStats;

typedef enum { PX_IO_OK, PX_IO_MISSING, PX_IO_INVALID, PX_IO_ERROR } StorageStatus;

typedef struct {
    uint64_t (*time_us)(void *);
    RawInput (*sample)(void *);
    /* The backend can borrow the framebuffer until it reports ready again. */
    bool (*present)(void *, const uint8_t pixels[PX_FRAME_BYTES]);
    bool (*display_settings)(void *, uint8_t contrast, bool flipped);
    StorageStatus (*load)(void *, void *, size_t);
    bool (*save)(void *, const void *, size_t);
    void (*log)(void *, const char *);
    PlatformStats (*stats)(void *);
    bool (*ready_to_render)(void *);
    /* Asynchronous backends report visibility after a complete frame. */
    bool (*display_visible)(void *);
} PlatformOps;

#endif

