#ifndef PIXEL_ENGINE_H
#define PIXEL_ENGINE_H
#include "pixel/render.h"
#include "pixel/storage.h"

typedef enum {
    CAT_ALL, CAT_CLASSIC, CAT_PUZZLE, CAT_ARCADE, CAT_ACTION, CAT_SIM, CAT_ORIGINAL,
    CAT_COUNT
} Category;
typedef struct {
    Arena *arena;
    Rng rng;
    uint32_t seed, ticks, score;
    ScoreEntry record;
    uint16_t stages;
    uint8_t mode;
    bool done, won, progress_changed, checkpoint_pending;
} GameContext;
static inline void px_finish(GameContext *c, uint32_t score, bool won) {
    if (!c->done) { c->done=true; c->won=won; c->score=score; }
}
static inline void px_checkpoint(GameContext *c, uint16_t stages) {
    c->stages=stages;
    c->record.stages=stages;
    c->checkpoint_pending=true;
}
typedef struct {
    uint16_t id;
    Category category;
    const char *title, *objective, *controls, *rules;
    const char *const *modes;
    uint8_t mode_count;
    bool best_time;
    size_t state_size, state_align;
    bool (*init)(GameContext *, void *);
    void (*update)(GameContext *, void *, const InputState *);
    void (*render)(const GameContext *, const void *, Renderer *);
    void (*destroy)(GameContext *, void *);
    bool (*test)(void);
} GameDef;
extern const GameDef *const px_registry[];
extern const size_t px_registry_count;

typedef enum {
    SC_SPLASH, SC_CALIBRATE, SC_LAUNCHER, SC_INFO, SC_GAME, SC_PAUSE,
    SC_HELP, SC_SETTINGS, SC_CONFIRM, SC_RESULT, SC_DIAG, SC_SCORES, SC_ERROR
} Scene;
typedef enum { CF_RESTART, CF_EXIT, CF_RESET } ConfirmAction;
enum { PX_SCREENSAVER_IDLE_US=60000000 };

typedef struct {
    const PlatformOps *ops;
    void *platform;
    const GameDef *const *registry;
    size_t registry_count;
    Arena arena;
    Renderer renderer;
    InputTracker input;
    SaveData saves;
    GameContext game;
    const GameDef *active;
    void *state;
    Rng rng;
    uint64_t last_us, next_input, next_frame, splash_end;
    uint32_t accumulator, dropped_ticks, total_ticks, frame_us, display_us, frame_period;
    uint32_t frame_count, display_errors;
    uint64_t last_frame_at, frame_time, last_activity_us;
    uint8_t category, selected, cursor, mode;
    Scene scene, return_scene, settings_parent, confirm_parent;
    ConfirmAction confirm;
    bool select_long, storage_warning, dirty, display_warning, screensaver, display_paused;
    uint8_t cal_step;
    uint16_t cal_count;
    uint32_t cal_sum[PX_AXES];
    uint16_t cal_low[PX_AXES],cal_high[PX_AXES];
    Calibration candidate;
    uint64_t cal_since;
    bool cal_error, smoke;
    const char *error;
} Engine;

void px_engine_init(Engine *e,const PlatformOps *ops,void *platform,
                    const GameDef *const *registry,size_t count,void *arena,size_t size,
                    uint32_t seed,uint32_t frame_period,bool smoke);
void px_engine_step(Engine *e);
bool px_engine_launch(Engine *e,const GameDef *game,uint32_t seed,uint8_t mode);
void px_engine_exit(Engine *e);
bool px_engine_save(Engine *e);
#endif

