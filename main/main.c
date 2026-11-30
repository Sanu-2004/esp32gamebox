#include "platform_esp32.h"
#include "esp_log.h"

void app_main(void) {
    if (!pixel_esp32_run()) ESP_LOGE("pixel32","Input hardware initialization failed");
}

