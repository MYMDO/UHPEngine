# UHPEngine ESP-IDF Component
# CMakeLists.txt for ESP32-S3 main component

idf_component_register(
    SRCS 
        "app_main.c"
        "comm/uhpe_parallel_bus.c"
        "safety/uhpe_safety.c"
        "protocols/uhpe_spi_flash.c"
        "protocols/uhpe_i2c_eeprom.c"
        "protocols/uhpe_swd.c"
        "protocols/uhpe_jtag.c"
        "chip_db/uhpe_chip_db.c"
        "web/uhpe_web_server.c"
        "web/uhpe_rest_api.c"
    INCLUDE_DIRS 
        "."
        "config"
        "comm"
        "safety"
        "protocols"
        "chip_db"
        "web"
    REQUIRES 
        esp_timer
        nvs_flash
        spiffs
        esp_http_server
        wifi
        driver
)

# Component config
menuconfig(UHPE_COMPONENT)
    bool "Enable UHPEngine component"
    default y
    help
        Enable UHPEngine Universal Hardware Programmer support
