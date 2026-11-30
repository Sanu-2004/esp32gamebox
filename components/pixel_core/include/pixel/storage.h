#ifndef PIXEL_STORAGE_H
#define PIXEL_STORAGE_H
#include "pixel/input.h"

enum { PX_GAME_COUNT = 30 };
typedef struct { uint32_t best, seed; uint16_t stages, progress; } ScoreEntry;
typedef struct {
    Calibration cal;
    uint8_t contrast, flipped, calibrated;
    ScoreEntry games[PX_GAME_COUNT];
} SaveData;
enum { PX_SAVE_BYTES = 400 };

void px_save_defaults(SaveData *s);
void px_save_encode(const SaveData *s, uint8_t out[PX_SAVE_BYTES]);
bool px_save_decode(SaveData *s, const uint8_t in[PX_SAVE_BYTES]);
bool px_score(SaveData *s, unsigned id, uint32_t value, bool best_time,
              uint32_t seed, uint16_t stages);
#endif

