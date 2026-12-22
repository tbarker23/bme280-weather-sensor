#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "bme280.h"

#define I2C_SDA GPIO_NUM_8
#define I2C_SCL GPIO_NUM_9
#define I2C_FREQ 100000
#define BME_ADDRESS 0x76

static const char *TAG = "BME280";

static i2c_master_bus_handle_t bus_handle;
static i2c_master_dev_handle_t dev_handle;

/* Read registers from the physical sensor */
static BME280_INTF_RET_TYPE sensor_read(
    uint8_t reg,
    uint8_t *data,
    uint32_t len,
    void *intf_ptr)
{
    i2c_master_dev_handle_t handle =
        *(i2c_master_dev_handle_t *)intf_ptr;

    return i2c_master_transmit_receive(
        handle, &reg, 1, data, len, 1000
    ) == ESP_OK ? 0 : -1;
}

/* Write registers to the physical sensor */
static BME280_INTF_RET_TYPE sensor_write(
    uint8_t reg,
    const uint8_t *data,
    uint32_t len,
    void *intf_ptr)
{
    i2c_master_dev_handle_t handle =
        *(i2c_master_dev_handle_t *)intf_ptr;

    uint8_t buffer[64];

    if (len > sizeof(buffer) - 1) {
        return -1;
    }

    buffer[0] = reg;
    memcpy(&buffer[1], data, len);

    return i2c_master_transmit(
        handle, buffer, len + 1, 1000
    ) == ESP_OK ? 0 : -1;
}

/* Timing callback required by Bosch driver */
static void sensor_delay(
    uint32_t period,
    void *intf_ptr)
{
    (void)intf_ptr;

    if (period >= 10000) {
        vTaskDelay(pdMS_TO_TICKS(
            (period + 999) / 1000
        ) + 1);
    } else {
        esp_rom_delay_us(period);
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting physical weather sensor");

    /* Configure the ESP32-S3 I2C bus */
    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    ESP_ERROR_CHECK(
        i2c_new_master_bus(&bus_config, &bus_handle)
    );

    /* Register the BME280 on the I2C bus */
    i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BME_ADDRESS,
        .scl_speed_hz = I2C_FREQ,
    };

    ESP_ERROR_CHECK(
        i2c_master_bus_add_device(
            bus_handle, &device_config, &dev_handle
        )
    );

    /* Connect Bosch driver to our I2C functions */
    struct bme280_dev sensor = {
        .intf = BME280_I2C_INTF,
        .intf_ptr = &dev_handle,
        .read = sensor_read,
        .write = sensor_write,
        .delay_us = sensor_delay,
    };

    int8_t result = bme280_init(&sensor);

    if (result != BME280_OK) {
        ESP_LOGE(TAG, "Initialization failed: %d", result);
        return;
    }

    ESP_LOGI(TAG, "BME280 initialized successfully");
    ESP_LOGI(TAG, "Chip ID: 0x%02X", sensor.chip_id);

    /* Configure environmental measurements */
    struct bme280_settings settings = {
        .osr_h = BME280_OVERSAMPLING_1X,
        .osr_p = BME280_OVERSAMPLING_4X,
        .osr_t = BME280_OVERSAMPLING_2X,
        .filter = BME280_FILTER_COEFF_4,
        .standby_time = BME280_STANDBY_TIME_1000_MS,
    };

    result = bme280_set_sensor_settings(
        BME280_SEL_ALL_SETTINGS,
        &settings,
        &sensor
    );

    if (result != BME280_OK) {
        ESP_LOGE(TAG, "Configuration failed: %d", result);
        return;
    }

    result = bme280_set_sensor_mode(
        BME280_POWERMODE_NORMAL,
        &sensor
    );

    if (result != BME280_OK) {
        ESP_LOGE(TAG, "Mode setup failed: %d", result);
        return;
    }

    vTaskDelay(pdMS_TO_TICKS(1000));

    /* Continuously read real sensor measurements */
    while (1) {
        struct bme280_data data;

        result = bme280_get_sensor_data(
            BME280_ALL, &data, &sensor
        );

        if (result == BME280_OK) {
            double temp_c = data.temperature;
            double temp_f = temp_c * 9.0 / 5.0 + 32.0;
            double pressure_hpa = data.pressure / 100.0;
            double pressure_inhg = pressure_hpa * 0.029529983;

            printf("\n");
            printf("================================\n");
            printf("       BME280 WEATHER SENSOR\n");
            printf("================================\n");
            printf("Temperature: %.2f F\n", temp_f);
            printf("Temperature: %.2f C\n", temp_c);
            printf("Humidity:    %.2f %%\n", data.humidity);
            printf("Pressure:    %.2f hPa\n", pressure_hpa);
            printf("Pressure:    %.2f inHg\n", pressure_inhg);
            printf("================================\n");
        } else {
            ESP_LOGE(TAG, "Sensor read failed: %d", result);
        }

        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
