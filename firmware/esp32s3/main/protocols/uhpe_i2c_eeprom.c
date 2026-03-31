/**
 * @file uhpe_i2c_eeprom.c
 * @brief I2C EEPROM Programming Implementation
 * @version 1.0.0
 */

#include <string.h>
#include "uhpe_i2c_eeprom.h"
#include "uhpe_config.h"
#include "driver/i2c.h"

static bool g_initialized = false;
static uhpe_i2c_eeprom_config_t g_config;

static esp_err_t i2c_master_init(void)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = UHPE_I2C_MASTER_SDA_GPIO,
        .scl_io_num = UHPE_I2C_MASTER_SCL_GPIO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = UHPE_I2C_MASTER_FREQ_HZ,
    };
    
    ESP_ERROR_CHECK(i2c_param_config(UHPE_I2C_MASTER_NUM, &conf));
    ESP_ERROR_CHECK(i2c_driver_install(UHPE_I2C_MASTER_NUM, conf.mode, 0, 0, 0));
    
    return ESP_OK;
}

esp_err_t uhpe_i2c_eeprom_init(uint16_t device_addr)
{
    if (g_initialized) {
        return ESP_OK;
    }
    
    ESP_ERROR_CHECK(i2c_master_init());
    
    g_config.device_addr = device_addr;
    g_config.page_size = I2C_EEPROM_PAGE_SIZE;
    g_config.addr_bytes = 2;
    g_config.supports_seq = true;
    g_config.size_bytes = 0;
    
    g_initialized = true;
    
    ESP_LOGI("I2C_EEPROM", "Initialized, device addr: 0x%02X", device_addr);
    return ESP_OK;
}

esp_err_t uhpe_i2c_eeprom_detect(uhpe_chip_info_t *info)
{
    uint8_t test_data;
    esp_err_t ret;
    
    ret = uhpe_i2c_eeprom_read(0x0000, &test_data, 1);
    
    if (ret == ESP_OK) {
        if (info) {
            memset(info, 0, sizeof(uhpe_chip_info_t));
            snprintf(info->name, sizeof(info->name), "I2C EEPROM");
            snprintf(info->manufacturer, sizeof(info->manufacturer), "Generic");
            info->size_bytes = g_config.size_bytes ?: 65536;
            info->protocol = PROTOCOL_I2C;
        }
        return ESP_OK;
    }
    
    return ESP_ERR_NOT_FOUND;
}

esp_err_t uhpe_i2c_eeprom_read(uint16_t addr, uint8_t *buf, size_t len)
{
    if (!g_initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    ESP_ERROR_CHECK(i2c_master_start(cmd));
    
    if (g_config.addr_bytes == 2) {
        ESP_ERROR_CHECK(i2c_master_write_byte(cmd, (g_config.device_addr << 1) | I2C_MASTER_WRITE, true));
        ESP_ERROR_CHECK(i2c_master_write_byte(cmd, (addr >> 8) & 0xFF, true));
        ESP_ERROR_CHECK(i2c_master_write_byte(cmd, addr & 0xFF, true));
    } else {
        ESP_ERROR_CHECK(i2c_master_write_byte(cmd, (g_config.device_addr << 1) | I2C_MASTER_WRITE, true));
        ESP_ERROR_CHECK(i2c_master_write_byte(cmd, addr & 0xFF, true));
    }
    
    ESP_ERROR_CHECK(i2c_master_start(cmd));
    ESP_ERROR_CHECK(i2c_master_write_byte(cmd, (g_config.device_addr << 1) | I2C_MASTER_READ, true));
    
    if (len > 1) {
        ESP_ERROR_CHECK(i2c_master_read(cmd, buf, len - 1, I2C_MASTER_ACK));
    }
    ESP_ERROR_CHECK(i2c_master_read_byte(cmd, buf + len - 1, I2C_MASTER_NACK));
    
    ESP_ERROR_CHECK(i2c_master_stop(cmd));
    
    esp_err_t ret = i2c_master_cmd_begin(UHPE_I2C_MASTER_NUM, cmd, pdMS_TO_TICKS(I2C_EEPROM_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    
    return ret;
}

esp_err_t uhpe_i2c_eeprom_write(uint16_t addr, const uint8_t *data, size_t len)
{
    if (!g_initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    
    size_t written = 0;
    
    while (written < len) {
        size_t page_remain = g_config.page_size - (addr % g_config.page_size);
        size_t chunk = (len - written) < page_remain ? (len - written) : page_remain;
        
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        ESP_ERROR_CHECK(i2c_master_start(cmd));
        ESP_ERROR_CHECK(i2c_master_write_byte(cmd, (g_config.device_addr << 1) | I2C_MASTER_WRITE, true));
        
        if (g_config.addr_bytes == 2) {
            ESP_ERROR_CHECK(i2c_master_write_byte(cmd, (addr >> 8) & 0xFF, true));
            ESP_ERROR_CHECK(i2c_master_write_byte(cmd, addr & 0xFF, true));
        } else {
            ESP_ERROR_CHECK(i2c_master_write_byte(cmd, addr & 0xFF, true));
        }
        
        ESP_ERROR_CHECK(i2c_master_write(cmd, data + written, chunk, true));
        ESP_ERROR_CHECK(i2c_master_stop(cmd));
        
        esp_err_t ret = i2c_master_cmd_begin(UHPE_I2C_MASTER_NUM, cmd, pdMS_TO_TICKS(I2C_EEPROM_TIMEOUT_MS));
        i2c_cmd_link_delete(cmd);
        
        if (ret != ESP_OK) {
            return ret;
        }
        
        ESP_ERROR_CHECK(uhpe_i2c_eeprom_wait_ready(I2C_EEPROM_TIMEOUT_MS));
        
        written += chunk;
        addr += chunk;
    }
    
    return ESP_OK;
}

esp_err_t uhpe_i2c_eeprom_erase(uint16_t addr, size_t len)
{
    uint8_t *buf = malloc(len);
    if (!buf) {
        return ESP_ERR_NO_MEM;
    }
    
    memset(buf, 0xFF, len);
    esp_err_t ret = uhpe_i2c_eeprom_write(addr, buf, len);
    
    free(buf);
    return ret;
}

bool uhpe_i2c_eeprom_verify(uint16_t addr, const uint8_t *expected, size_t len)
{
    uint8_t *buf = malloc(len);
    if (!buf) {
        return false;
    }
    
    esp_err_t ret = uhpe_i2c_eeprom_read(addr, buf, len);
    
    if (ret != ESP_OK) {
        free(buf);
        return false;
    }
    
    bool match = memcmp(buf, expected, len) == 0;
    free(buf);
    
    return match;
}

esp_err_t uhpe_i2c_eeprom_read_id(uint8_t *id, size_t *len)
{
    if (!id || !len) {
        return ESP_ERR_INVALID_ARG;
    }
    
    *len = g_config.addr_bytes;
    
    if (g_config.addr_bytes >= 1) {
        id[0] = (g_config.device_addr << 1) & 0xFF;
    }
    if (g_config.addr_bytes >= 2) {
        id[1] = g_config.device_addr & 0xFF;
    }
    
    return ESP_OK;
}

esp_err_t uhpe_i2c_eeprom_wait_ready(uint32_t timeout_ms)
{
    uint64_t start = esp_timer_get_time() / 1000;
    
    while ((esp_timer_get_time() / 1000 - start) < timeout_ms) {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        ESP_ERROR_CHECK(i2c_master_start(cmd));
        ESP_ERROR_CHECK(i2c_master_write_byte(cmd, (g_config.device_addr << 1) | I2C_MASTER_WRITE, true));
        ESP_ERROR_CHECK(i2c_master_stop(cmd));
        
        esp_err_t ret = i2c_master_cmd_begin(UHPE_I2C_MASTER_NUM, cmd, pdMS_TO_TICKS(10));
        i2c_cmd_link_delete(cmd);
        
        if (ret == ESP_OK) {
            return ESP_OK;
        }
        
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    
    return ESP_ERR_TIMEOUT;
}

void uhpe_i2c_operation(uhpe_cmd_packet_t *cmd)
{
    (void)cmd;
}
