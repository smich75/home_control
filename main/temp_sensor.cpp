#include <temp_sensor.h>
#include <bsp/esp32_p4_wifi6_touch_lcd_7b.h>
#include <esp_log.h>

static const char *TAG="TEMP_SENSOR.CPP";

static i2c_master_dev_handle_t aht20_dev;
static i2c_master_bus_handle_t bus_handle;
static TaskHandle_t temp_sensor_task_handle;
static uint32_t temperature_raw, humidity_raw;
static float temperature, humidity;

void read_aht20_on_bsp_bus(void)
{
    uint8_t cmd[3] = {0xAC, 0x33, 0x00};
    i2c_master_transmit(aht20_dev, cmd, sizeof(cmd), 100);
    vTaskDelay(pdMS_TO_TICKS(80)); // Attesa misura AHT20

    uint8_t data[6];
    i2c_master_receive(aht20_dev, data, sizeof(data), 100);

    uint32_t raw_hum = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | (data[3] >> 4);
    uint32_t raw_temp = (((uint32_t)data[3] & 0x0F) << 16) | ((uint32_t)data[4] << 8) | data[5];

    float humidity = (raw_hum * 100.0f) / 1048576.0f;
    float temperature = ((raw_temp * 200.0f) / 1048576.0f) - 50.0f;

    ESP_LOGI("AHT20", "Temp: %.2f C, Hum: %.2f %%", temperature, humidity);
}

void temp_sensor_task(void *pvParameters)   {
    bus_handle = bsp_i2c_get_handle();
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x38,
        .scl_speed_hz = 100000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_cfg, &aht20_dev));

    while (1)   {
        vTaskDelay(2000);
        read_aht20_on_bsp_bus();
    }
}

void initialize_aht20() {
    xTaskCreate(temp_sensor_task, "TEMP_SENSOR", 4096, NULL, 3, &temp_sensor_task_handle);
}