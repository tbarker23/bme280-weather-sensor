#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "i2c_bus.h"
#include "bme280.h"

#define SDA_PIN      8
#define SCL_PIN      9
#define I2C_FREQ     100000
#define BME280_ADDR  0x76

static const char *TAG = "BME280";

void app_main(void)
{
    i2c_config_t config = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = SDA_PIN,
        .scl_io_num = SCL_PIN,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ
    };

    i2c_bus_handle_t bus = i2c_bus_create(
        I2C_NUM_0, &config
    );

    if (!bus) {
        ESP_LOGE(TAG, "I2C initialization failed");
        return;
    }

    bme280_handle_t sensor = bme280_create(
        bus, BME280_ADDR
    );

    if (!sensor) {
        ESP_LOGE(TAG, "BME280 creation failed");
        return;
    }

    ESP_ERROR_CHECK(bme280_default_init(sensor));

    ESP_LOGI(TAG, "BME280 initialized successfully");

    while (1) {
        float temperature;
        float humidity;
        float pressure;

        if (bme280_read_temperature(sensor, &temperature) == ESP_OK &&
            bme280_read_humidity(sensor, &humidity) == ESP_OK &&
            bme280_read_pressure(sensor, &pressure) == ESP_OK) {

            ESP_LOGI(TAG, "Temperature: %.2f C / %.2f F",
                     temperature,
                     temperature * 1.8f + 32.0f);

            ESP_LOGI(TAG, "Humidity: %.2f %%", humidity);
            ESP_LOGI(TAG, "Pressure: %.2f hPa", pressure);
        } else {
            ESP_LOGE(TAG, "Sensor read failed");
        }

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
