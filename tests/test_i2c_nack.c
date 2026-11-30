#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef uint32_t TickType_t;
enum { I2C_STATUS_ACK_ERROR, I2C_STATUS_TIMEOUT };
typedef struct { int status; unsigned resets; bool cleared; } Master;
typedef struct { TickType_t release_tick; } Bus;
static TickType_t clock_tick, yielded_ticks;

static TickType_t xTaskGetTickCount(void) { return clock_tick; }
static bool i2c_ll_is_bus_busy(const Bus *bus) { return yielded_ticks<bus->release_tick; }
static void vTaskDelay(TickType_t ticks) {
    clock_tick+=ticks;
    yielded_ticks+=ticks;
}
static void s_i2c_hw_fsm_reset(Master *master,bool clear_bus) {
    ++master->resets;
    master->cleared=clear_bus;
}
#define atomic_store(target,value) (*(target)=(value))
#define ESP_LOGE(tag,message) ((void)0)

static bool check(TickType_t start,TickType_t release_tick,TickType_t ticks_to_wait,
                  TickType_t expected_yield,bool expect_reset) {
    Bus bus={.release_tick=release_tick};
    struct { Bus *dev; } context={.dev=&bus}, *hal=&context;
    Master state={.status=I2C_STATUS_ACK_ERROR}, *i2c_master=&state;
    clock_tick=start;
    yielded_ticks=0;

#include "../components/pixel_platform_esp32/i2c_nack_recovery.inc"

    int expected_status=expect_reset?I2C_STATUS_TIMEOUT:I2C_STATUS_ACK_ERROR;
    if (yielded_ticks==expected_yield && state.status==expected_status &&
        state.resets==(unsigned)expect_reset && state.cleared==expect_reset) return true;
    fprintf(stderr,"NACK recovery failed for release=%lu timeout=%lu\n",
            (unsigned long)release_tick,(unsigned long)ticks_to_wait);
    return false;
}

int main(void) {
    if (!check(0,0,35,0,false) || !check(0,3,35,3,false) ||
        !check(0,UINT32_MAX,35,35,true) || !check(0,UINT32_MAX,0,0,true) ||
        !check(UINT32_MAX-1,UINT32_MAX,4,4,true)) return 1;
    return 0;
}
