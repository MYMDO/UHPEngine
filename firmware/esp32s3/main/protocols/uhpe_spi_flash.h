/**
 * @file uhpe_spi_flash.h
 * @brief SPI Flash Programming Interface
 * @version 1.0.0
 */

#ifndef __UHPE_SPI_FLASH_H__
#define __UHPE_SPI_FLASH_H__

#include "uhpe_types.h"
#include "uhpe_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize SPI flash subsystem
 */
esp_err_t uhpe_spi_flash_init(void);

/**
 * @brief Detect SPI flash chip
 * @param info Chip information output
 * @return Error code
 */
esp_err_t uhpe_spi_flash_detect(uhpe_chip_info_t *info);

/**
 * @brief Read flash memory
 * @param addr Start address
 * @param buf Output buffer
 * @param len Number of bytes to read
 * @return Error code
 */
esp_err_t uhpe_spi_flash_read(uint32_t addr, uint8_t *buf, size_t len);

/**
 * @brief Write flash memory (page program)
 * @param addr Start address
 * @param data Data to write
 * @param len Number of bytes to write
 * @return Error code
 */
esp_err_t uhpe_spi_flash_write(uint32_t addr, const uint8_t *data, size_t len);

/**
 * @brief Erase flash sector(s)
 * @param addr Start address
 * @param len Number of bytes to erase
 * @param mode Erase mode (sector/block/chip)
 * @return Error code
 */
esp_err_t uhpe_spi_flash_erase(uint32_t addr, size_t len, const char *mode);

/**
 * @brief Verify flash content
 * @param addr Start address
 * @param expected Expected data
 * @param len Number of bytes to verify
 * @param errors Number of errors output
 * @return true if verified, false otherwise
 */
bool uhpe_spi_flash_verify(uint32_t addr, const uint8_t *expected, size_t len, size_t *errors);

/**
 * @brief Get flash ID (JEDEC)
 * @param jedec_id Output JEDEC ID (3 bytes)
 * @return Error code
 */
esp_err_t uhpe_spi_flash_read_id(uint8_t jedec_id[3]);

/**
 * @brief Read flash status register
 * @param status Status register value
 * @return Error code
 */
esp_err_t uhpe_spi_flash_read_status(uint8_t *status);

/**
 * @brief Wait for flash ready (write/erase complete)
 * @param timeout_ms Timeout in milliseconds
 * @return Error code (ESP_ERR_TIMEOUT if timeout)
 */
esp_err_t uhpe_spi_flash_wait_ready(uint32_t timeout_ms);

/**
 * @brief Perform raw SPI transfer
 * @param tx_data Transmit data
 * @param rx_data Receive data
 * @param len Transfer length
 * @return Error code
 */
esp_err_t uhpe_spi_flash_transfer(const uint8_t *tx_data, uint8_t *rx_data, size_t len);

/**
 * @brief Execute command handler from command queue
 */
void uhpe_spi_flash_operation(uhpe_cmd_packet_t *cmd);

#ifdef __cplusplus
}
#endif

#endif /* __UHPE_SPI_FLASH_H__ */
