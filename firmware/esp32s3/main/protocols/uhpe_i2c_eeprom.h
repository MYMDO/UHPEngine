/**
 * @file uhpe_i2c_eeprom.h
 * @brief I2C EEPROM Programming Interface
 * @version 1.0.0
 */

#ifndef __UHPE_I2C_EEPROM_H__
#define __UHPE_I2C_EEPROM_H__

#include "uhpe_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define I2C_EEPROM_MAX_SIZE       (512 * 1024)
#define I2C_EEPROM_PAGE_SIZE      64
#define I2C_EEPROM_TIMEOUT_MS     100

typedef struct {
    uint16_t device_addr;
    uint32_t size_bytes;
    uint16_t page_size;
    uint8_t addr_bytes;
    bool supports_seq;
} uhpe_i2c_eeprom_config_t;

esp_err_t uhpe_i2c_eeprom_init(uint16_t device_addr);
esp_err_t uhpe_i2c_eeprom_detect(uhpe_chip_info_t *info);
esp_err_t uhpe_i2c_eeprom_read(uint16_t addr, uint8_t *buf, size_t len);
esp_err_t uhpe_i2c_eeprom_write(uint16_t addr, const uint8_t *data, size_t len);
esp_err_t uhpe_i2c_eeprom_erase(uint16_t addr, size_t len);
bool uhpe_i2c_eeprom_verify(uint16_t addr, const uint8_t *expected, size_t len);
esp_err_t uhpe_i2c_eeprom_read_id(uint8_t *id, size_t *len);
esp_err_t uhpe_i2c_eeprom_wait_ready(uint32_t timeout_ms);
void uhpe_i2c_operation(uhpe_cmd_packet_t *cmd);

#ifdef __cplusplus
}
#endif

#endif /* __UHPE_I2C_EEPROM_H__ */
