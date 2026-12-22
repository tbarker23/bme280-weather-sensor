idf_component_register(
    SRCS "bme280_main.c"
    INCLUDE_DIRS "."
    REQUIRES esp_driver_i2c bme280
)
