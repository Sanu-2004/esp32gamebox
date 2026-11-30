#include "platform_headless.h"
#include <string.h>

static uint64_t time_us(void *arg) { return ((Headless *)arg)->clock; }
static RawInput sample(void *arg) { return ((Headless *)arg)->input; }
static bool present(void *arg,const uint8_t *pixels) {
    Headless *host=arg;
    if (host->fail_display) return false;
    memcpy(host->frame,pixels,PX_FRAME_BYTES); ++host->frames;
    return true;
}
static bool display(void *arg,uint8_t contrast,bool flipped) {
    Headless *host=arg;
    host->contrast=contrast;
    host->flipped=flipped;
    ++host->display_changes;
    return true;
}
static StorageStatus load(void *arg,void *data,size_t length) {
    Headless *host=arg;
    if (!host->has_record) return PX_IO_MISSING;
    if (length!=sizeof host->record) return PX_IO_INVALID;
    memcpy(data,host->record,length);
    return PX_IO_OK;
}
static bool save(void *arg,const void *data,size_t length) {
    Headless *host=arg;
    if (length!=sizeof host->record || host->fail_write) return false;
    memcpy(host->record,data,length); host->has_record=true; ++host->writes;
    return true;
}
static void log_msg(void *arg,const char *message) {
    (void)message; ++((Headless *)arg)->messages;
}
static bool ready_to_render(void *arg) { return !((Headless *)arg)->display_busy; }
static bool display_visible(void *arg) {
    const Headless *host=arg;
    return !host->display_offline && !host->fail_display;
}
const PlatformOps headless_ops={time_us,sample,present,display,load,save,log_msg,NULL,ready_to_render,display_visible};
void headless_init(Headless *host) {
    *host=(Headless){0};
    for (unsigned i=0;i<PX_AXES;++i) host->input.axis[i]=2048;
}
void headless_advance(Headless *host,Engine *engine,uint64_t duration) {
    while (duration) {
        uint64_t quantum=duration<4000?duration:4000;
        host->clock+=quantum;
        px_engine_step(engine);
        duration-=quantum;
    }
}

