/* Included in the synchronous ESP-IDF I2C_EVENT_NACK branch. */
const TickType_t nack_start = xTaskGetTickCount();
while (i2c_ll_is_bus_busy(hal->dev)) {
    if (xTaskGetTickCount() - nack_start >= ticks_to_wait) {
        atomic_store(&i2c_master->status, I2C_STATUS_TIMEOUT);
        s_i2c_hw_fsm_reset(i2c_master, true);
        ESP_LOGE(TAG, "I2C NACK left the bus busy; controller reset");
        break;
    }
    vTaskDelay(1);
}
