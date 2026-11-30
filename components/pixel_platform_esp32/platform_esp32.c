#include "platform_esp32.h"
#include "pixel/engine.h"
#include "pixel/sh1106.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

static const char *const tag="pixel32";
static const gpio_num_t buttons[]={GPIO_NUM_14,GPIO_NUM_18,GPIO_NUM_25,GPIO_NUM_26};
static const adc_channel_t channels[]={ADC_CHANNEL_6,ADC_CHANNEL_7,ADC_CHANNEL_4,ADC_CHANNEL_5};
static const gpio_num_t oled_sda=GPIO_NUM_21, oled_scl=GPIO_NUM_22;
enum { INTERNAL_RAM=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT };

typedef struct {
    Sh1106 oled;
    i2c_master_bus_handle_t bus;
    i2c_master_dev_handle_t device;
    adc_oneshot_unit_handle_t adc;
    nvs_handle_t nvs;
    uint64_t retry_at;
    uint32_t errors, flash_bytes, frame_io, last_io;
    const uint8_t *frame;
    uint8_t page;
    RawInput last;
    uint8_t contrast;
    bool flipped, storage_ready, online;
    uint64_t last_frame_at;
    uint32_t display_frame_us;
    esp_err_t last_write_error;
} EspPlatform;
static EspPlatform platform;
static Engine engine;
#ifdef CONFIG_PIXEL_I2C_SLOW
enum { BUS_SPEED=100000, FRAME_PERIOD=125000 };
#else
enum { BUS_SPEED=400000, FRAME_PERIOD=33333 };
#endif

static uint64_t now_us(void *unused) {
    (void)unused;
    return (uint64_t)esp_timer_get_time();
}
static bool write_oled(void *arg,const uint8_t *data,size_t size) {
    EspPlatform *p=arg;
    p->last_write_error=i2c_master_transmit(p->device,data,size,35);
    return p->last_write_error==ESP_OK;
}
static esp_err_t connect_oled(EspPlatform *p) {
    if (!p->bus || !gpio_get_level(oled_scl)) return ESP_ERR_INVALID_STATE;
    if (!gpio_get_level(oled_sda)) {
        /* The display can hold SDA across an ESP32 reset mid-transfer. */
        esp_err_t err=i2c_master_bus_reset(p->bus);
        if (err!=ESP_OK) return err;
        if (!gpio_get_level(oled_sda) || !gpio_get_level(oled_scl))
            return ESP_ERR_INVALID_STATE;
    }
    uint8_t address=0x3C;
    esp_err_t err=i2c_master_probe(p->bus,address,30);
    if (err==ESP_ERR_NOT_FOUND) {
        address=0x3D;
        err=i2c_master_probe(p->bus,address,30);
    }
    if (err!=ESP_OK) return err;
    i2c_device_config_t config={
        .dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=address,.scl_speed_hz=BUS_SPEED
    };
    err=i2c_master_bus_add_device(p->bus,&config,&p->device);
    if (err!=ESP_OK) return err;
    p->last_write_error=ESP_OK;
    if (!sh1106_init(&p->oled,write_oled,p,CONFIG_PIXEL_OLED_OFFSET,p->contrast,p->flipped)) {
        return p->last_write_error!=ESP_OK?p->last_write_error:ESP_FAIL;
    }
    ESP_LOGI(tag,"SH1106 at 0x%02x, %u Hz",address,(unsigned)BUS_SPEED);
    return ESP_OK;
}
static void display_failed(EspPlatform *p,const char *stage,esp_err_t err) {
    ++p->errors;
    if (p->device) {
        i2c_master_bus_rm_device(p->device);
        p->device=NULL;
    }
    p->online=false;
    p->last_frame_at=0;
    p->display_frame_us=0;
    p->retry_at=now_us(NULL)+3000000;
    if (p->errors==1 || p->errors%20==0)
        ESP_LOGW(tag,"SH1106 %s failed: %s, SDA21=%d SCL22=%d; retry every 3 s, errors=%lu",
                 stage,esp_err_to_name(err),gpio_get_level(oled_sda),gpio_get_level(oled_scl),
                 (unsigned long)p->errors);
}
static bool ready_to_render(void *arg) {
    EspPlatform *p=arg;
    return !p->online || !p->frame || p->page>=8;
}
static bool display_visible(void *arg) {
    const EspPlatform *p=arg;
    return p->online && p->last_frame_at!=0;
}
static bool present(void *arg,const uint8_t *frame) {
    EspPlatform *p=arg;
    /* The engine leaves this buffer intact until all eight pages are processed. */
    p->frame=frame; p->page=0; p->frame_io=0;
    return p->online;
}
static void pump_oled(EspPlatform *p) {
    if (!p->online) {
        if (now_us(NULL)<p->retry_at) return;
        esp_err_t err=connect_oled(p);
        if (err!=ESP_OK) { display_failed(p,"connect (0x3C/0x3D)",err); return; }
        p->online=true;
        p->page=0; p->frame_io=0;
    }
    if (!p->frame || p->page>=8) return;
    uint64_t before=now_us(NULL);
    if (!sh1106_present_page(&p->oled,p->frame,p->page)) {
        display_failed(p,"page transfer",p->last_write_error);
        return;
    }
    uint64_t finished=now_us(NULL);
    p->frame_io+=(uint32_t)(finished-before);
    if (++p->page==8) {
        p->last_io=p->frame_io;
        if (p->last_frame_at) p->display_frame_us=(uint32_t)(finished-p->last_frame_at);
        else ESP_LOGI(tag,"First OLED frame completed, I2C time %lu us",(unsigned long)p->last_io);
        p->last_frame_at=finished;
    }
}
static bool display_settings(void *arg,uint8_t contrast,bool flipped) {
    EspPlatform *p=arg;
    p->contrast=contrast; p->flipped=flipped;
    if (!p->online) return true;
    if (sh1106_set_contrast(&p->oled,contrast) &&
        sh1106_set_orientation(&p->oled,flipped)) return true;
    display_failed(p,"settings transfer",p->last_write_error);
    return false;
}
static RawInput sample(void *arg) {
    EspPlatform *p=arg;
    RawInput raw=p->last;
    raw.buttons=0;
    for (unsigned i=0;i<PX_AXES;++i) {
        unsigned total=0,count=0;
        for (unsigned k=0;k<4;++k) {
            int result;
            if (adc_oneshot_read(p->adc,channels[i],&result)==ESP_OK) {
                total+=(unsigned)result; ++count;
            }
        }
        if (count) raw.axis[i]=(uint16_t)(total/count);
    }
    for (unsigned i=0;i<PX_BUTTONS;++i)
        if (!gpio_get_level(buttons[i])) raw.buttons|=(uint8_t)(1u<<i);
    p->last=raw;
    return raw;
}
static StorageStatus load(void *arg,void *data,size_t size) {
    EspPlatform *p=arg;
    if (!p->storage_ready) return PX_IO_ERROR;
    size_t len=size;
    esp_err_t rc=nvs_get_blob(p->nvs,"record",data,&len);
    if (rc==ESP_ERR_NVS_NOT_FOUND) return PX_IO_MISSING;
    if (rc==ESP_ERR_NVS_INVALID_LENGTH || (rc==ESP_OK && len!=size)) return PX_IO_INVALID;
    return rc==ESP_OK?PX_IO_OK:PX_IO_ERROR;
}
static bool save(void *arg,const void *data,size_t size) {
    EspPlatform *p=arg;
    return p->storage_ready && nvs_set_blob(p->nvs,"record",data,size)==ESP_OK &&
           nvs_commit(p->nvs)==ESP_OK;
}
static void log_msg(void *unused,const char *msg) {
    (void)unused;
    ESP_LOGI(tag,"%s",msg);
}
static PlatformStats stats(void *arg) {
    EspPlatform *p=arg;
    return (PlatformStats){
        heap_caps_get_free_size(INTERNAL_RAM),heap_caps_get_minimum_free_size(INTERNAL_RAM),
        heap_caps_get_largest_free_block(INTERNAL_RAM),uxTaskGetStackHighWaterMark(NULL),
        p->errors,p->flash_bytes,p->last_io,p->display_frame_us
    };
}
static const PlatformOps ops={now_us,sample,present,display_settings,load,save,log_msg,stats,ready_to_render,display_visible};

bool pixel_esp32_run(void) {
    EspPlatform *p=&platform;
    adc_oneshot_unit_init_cfg_t unit={.unit_id=ADC_UNIT_1};
    adc_oneshot_chan_cfg_t channel={.atten=ADC_ATTEN_DB_12,.bitwidth=ADC_BITWIDTH_12};
    if (adc_oneshot_new_unit(&unit,&p->adc)!=ESP_OK) return false;
    for (unsigned i=0;i<PX_AXES;++i) {
        p->last.axis[i]=2048;
        if (adc_oneshot_config_channel(p->adc,channels[i],&channel)!=ESP_OK) return false;
    }
    gpio_config_t pins={
        .mode=GPIO_MODE_INPUT,.pull_up_en=GPIO_PULLUP_ENABLE,.pull_down_en=GPIO_PULLDOWN_DISABLE,
        .intr_type=GPIO_INTR_DISABLE
    };
    for (unsigned i=0;i<PX_BUTTONS;++i) pins.pin_bit_mask|=UINT64_C(1)<<buttons[i];
    if (gpio_config(&pins)!=ESP_OK) return false;
    const i2c_master_bus_config_t bus={
        .i2c_port=I2C_NUM_0,.sda_io_num=oled_sda,.scl_io_num=oled_scl,
        .clk_source=I2C_CLK_SRC_DEFAULT,.glitch_ignore_cnt=7,
#ifdef CONFIG_PIXEL_I2C_INTERNAL_PULLUPS
        .flags.enable_internal_pullup=true,
#endif
    };
    if (i2c_new_master_bus(&bus,&p->bus)!=ESP_OK)
        ESP_LOGE(tag,"Failed to configure I2C master");
    p->storage_ready=nvs_flash_init()==ESP_OK &&
        nvs_open("pixel32",NVS_READWRITE,&p->nvs)==ESP_OK;
    if (!p->storage_ready) ESP_LOGW(tag,"NVS unavailable. Existing flash data retained.");
    if (esp_flash_get_physical_size(NULL,&p->flash_bytes)==ESP_OK)
        ESP_LOGI(tag,"Detected flash %lu bytes",(unsigned long)p->flash_bytes);
    size_t capacity=CONFIG_PIXEL_ARENA_KIB*1024u;
    void *arena=heap_caps_malloc(capacity,INTERNAL_RAM);
    if (!arena) ESP_LOGE(tag,"Cannot reserve %u-byte game arena",(unsigned)capacity);
    PlatformStats boot=stats(p);
    ESP_LOGI(tag,"Boot RAM free %u min %u largest %u stack %u",
             (unsigned)boot.heap_free,(unsigned)boot.heap_min,
             (unsigned)boot.heap_largest,(unsigned)boot.stack_min);
    bool smoke=!gpio_get_level(GPIO_NUM_26);
#ifdef CONFIG_PIXEL_SMOKE
    smoke=true;
#endif
    px_engine_init(&engine,&ops,p,px_registry,px_registry_count,arena,capacity,(uint32_t)esp_timer_get_time(),FRAME_PERIOD,smoke);
    for (;;) {
        px_engine_step(&engine);
        pump_oled(p);
        vTaskDelay(1);
    }
}

