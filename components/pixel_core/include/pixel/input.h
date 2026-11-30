#ifndef PIXEL_INPUT_H
#define PIXEL_INPUT_H
#include "pixel/platform.h"
#include "pixel/support.h"

typedef struct { uint16_t min, center, max; } AxisCal;
typedef struct { AxisCal axis[PX_AXES]; uint8_t invert, deadzone; } Calibration;
typedef struct { bool held, pressed, released, long_pressed; uint32_t held_ms; } Button;
typedef struct {
    Vec axis;
    Direction dir;
    bool edge, repeat;
    Button click;
} Stick;
typedef struct { Stick left, right; Button start, select; } InputState;
typedef struct {
    uint64_t changed, down;
    bool raw, held, long_sent, blocked;
    Button pending;
} Debounce;
typedef struct {
    Direction dir, pending;
    bool edge, blocked;
    uint64_t next;
} DirectionInput;
typedef struct {
    RawInput raw;
    Vec axis[2];
    Debounce button[PX_BUTTONS];
    DirectionInput stick[2];
} InputTracker;

Calibration px_cal_defaults(void);
bool px_cal_valid(const Calibration *cal);
Vec px_normalize(const RawInput *raw, const Calibration *cal, unsigned stick);
Direction px_direction(Vec v, Direction current);
uint8_t px_direction8(Vec v, uint8_t current);
void px_input_sample(InputTracker *in, RawInput raw, const Calibration *cal, uint64_t now);
InputState px_input_take(InputTracker *in);
void px_input_block(InputTracker *in);
#endif

