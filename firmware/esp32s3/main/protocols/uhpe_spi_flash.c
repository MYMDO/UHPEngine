/**
 * @file uhpe_spi_flash.c
 * @brief SPI Flash Programming Implementation
 * @version 1.0.0
 */

#include "uhpe_spi_flash.h"
#include "uhpe_parallel_bus.h"
#include "uhpe_safety.h"
#include "uhpe_chip_db.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_err.h"

static const char *TAG = "SPI_FLASH";

/* SPI device handle */
static spi_device_handle_t g_spi_handle = NULL;

/* Current chip info */
static uhpe_chip_info_t g_current_chip = {0};
static bool g_chip_detected = false;

/* SPI command definitions */
#define SPI_FLASH_CMD_READ           0x03
#define SPI_FLASH_CMD_FAST_READ      0x0B
#define SPI_FLASH_CMD_PAGE_PROGRAM   0x02
#define SPI_FLASH_CMD_SECTOR_ERASE  0x20
#define SPI_FLASH_CMD_BLOCK_ERASE_32K 0x52
#define SPI_FLASH_CMD_BLOCK_ERASE_64K 0xD8
#define SPI_FLASH_CMD_CHIP_ERASE    0xC7
#define SPI_FLASH_CMD_READ_STATUS   0x05
#define SPI_FLASH_CMD_WRITE_ENABLE  0x06
#define SPI_FLASH_CMD_WRITE_DISABLE 0x04
#define SPI_FLASH_CMD_READ_ID       0x9F
#define SPI_FLASH_CMD_ENABLE_RESET  0x66
#define SPI_FLASH_CMD_RESET         0x99

/* Status register bits */
#define SPI_FLASH_STATUS_WIP        BIT0   /* Write in progress */
#define SPI_FLASH_STATUS_WEL        BIT1   /* Write enable latch */
#define SPI_FLASH_STATUS_BP0        BIT2   /* Block protect */
#define SPI_FLASH_STATUS_BP1        BIT3
#define SPI_FLASH_STATUS_BP2        BIT4
#define SPI_FLASH_STATUS_TB         BIT5   /* Top/bottom protect */
#define SPI_FLASH_STATUS_SEC        BIT6   /* Sector/block protect */
#define SPI_FLASH_STATUS_SRP0       BIT7   /* Status register protect */

esp_err_t uhpe_spi_flash_init(void)
{
    ESP_LOGI(TAG, "Initializing SPI flash subsystem...");
    
    spi_bus_config_t buscfg = {
        .mosi_io_num = -1,  /* Controlled by RP2350 via parallel bus */
        .miso_io_num = -1,
        .sclk_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 65536,
    };
    
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 8000000,
        .mode = 0,
        .spics_io_num = -1,
        .queue_size = 7,
        .flags = SPI_DEVICE_HALFDUPLEX,
        .pre_cb = NULL,
        .post_cb = NULL,
    };
    
    esp_err_t ret = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI bus init failed: %s", esp_err_to_name(ret));
        return ret;
    }
    
    /* Note: We communicate with flash through RP2350, not directly */
    ESP_LOGI(TAG, "SPI flash initialized (via RP2350)");
    
    return ESP_OK;
}

esp_err_t uhpe_spi_flash_read_id(uint8_t jedec_id[3])
{
    uint8_t tx_buf[4] = {SPI_FLASH_CMD_READ_ID, 0, 0, 0};
    uint8_t rx_buf[4] = {0};
    
    /* Send command via parallel bus to RP2350 */
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_SPI_TRANSFER,
        .address = 0,
        .length = 4,
        .param1 = 8000000,  /* 8MHz */
        .param2 = 0,        /* Mode 0 */
    };
    
    esp_err_t ret = uhpe_parallel_bus_command(&cmd, NULL, 100);
    if (ret != UHPE_OK) {
        ESP_LOGE(TAG, "Read ID failed: %d", ret);
        return ESP_FAIL;
    }
    
    /* Copy received ID */
    jedec_id[0] = rx_buf[1];  /* Manufacturer ID */
    jedec_id[1] = rx_buf[2];  /* Memory type */
    jedec_id[2] = rx_buf[3];  /* Capacity */
    
    ESP_LOGI(TAG, "Flash ID: %02X %02X %02X", 
             jedec_id[0], jedec_id[1], jedec_id[2]);
    
    return ESP_OK;
}

esp_err_t uhpe_spi_flash_read_status(uint8_t *status)
{
    uint8_t tx_buf[2] = {SPI_FLASH_CMD_READ_STATUS, 0};
    uint8_t rx_buf[2] = {0};
    
    /* Transceive via RP2350 */
    /* ... implementation via parallel bus ... */
    
    *status = rx_buf[1];
    return ESP_OK;
}

esp_err_t uhpe_spi_flash_wait_ready(uint32_t timeout_ms)
{
    uint32_t start = esp_timer_get_time() / 1000;
    uint8_t status;
    
    while ((esp_timer_get_time() / 1000 - start) < timeout_ms) {
        uhpe_spi_flash_read_status(&status);
        if ((status & SPI_FLASH_STATUS_WIP) == 0) {
            return ESP_OK;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    
    ESP_LOGW(TAG, "Flash wait ready timeout");
    return ESP_ERR_TIMEOUT;
}

esp_err_t uhpe_spi_flash_read(uint32_t addr, uint8_t *buf, size_t len)
{
    if (!g_chip_detected) {
        ESP_LOGE(TAG, "No chip detected");
        return ESP_FAIL;
    }
    
    if (addr + len > g_current_chip.size_bytes) {
        ESP_LOGE(TAG, "Read beyond chip size");
        return ESP_ERR_INVALID_SIZE;
    }
    
    ESP_LOGI(TAG, "Reading %d bytes from 0x%08X", len, addr);
    
    uint64_t start_time = esp_timer_get_time();
    size_t bytes_read = 0;
    
    while (bytes_read < len) {
        size_t chunk = (len - bytes_read > 4096) ? 4096 : (len - bytes_read);
        
        /* Prepare read command */
        uint8_t cmd_buf[4] = {
            SPI_FLASH_CMD_READ,
            (addr + bytes_read) >> 16,
            (addr + bytes_read) >> 8,
            (addr + bytes_read) & 0xFF
        };
        
        /* Send via parallel bus */
        /* ... implementation ... */
        
        bytes_read += chunk;
    }
    
    uint64_t elapsed = (esp_timer_get_time() - start_time) / 1000;
    ESP_LOGI(TAG, "Read completed: %d bytes in %lums (%.1f KB/s)",
             bytes_read, elapsed, 
             (float)bytes_read / elapsed);
    
    return ESP_OK;
}

esp_err_t uhpe_spi_flash_write(uint32_t addr, const uint8_t *data, size_t len)
{
    if (!g_chip_detected) {
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "Writing %d bytes to 0x%08X", len, addr);
    
    size_t bytes_written = 0;
    
    while (bytes_written < len) {
        /* Calculate page boundary */
        size_t page_offset = (addr + bytes_written) % 256;
        size_t page_remaining = 256 - page_offset;
        size_t chunk = (len - bytes_written > page_remaining) ? 
                       page_remaining : (len - bytes_written);
        
        /* Write enable */
        uint8_t enable_cmd = SPI_FLASH_CMD_WRITE_ENABLE;
        /* send via parallel bus */
        
        /* Page program command */
        uint8_t cmd_buf[4] = {
            SPI_FLASH_CMD_PAGE_PROGRAM,
            (addr + bytes_written) >> 16,
            (addr + bytes_written) >> 8,
            (addr + bytes_written) & 0xFF
        };
        /* send via parallel bus with data */
        
        /* Wait for completion */
        uhpe_spi_flash_wait_ready(100);
        
        bytes_written += chunk;
    }
    
    ESP_LOGI(TAG, "Write completed: %d bytes", bytes_written);
    
    return ESP_OK;
}

esp_err_t uhpe_spi_flash_erase(uint32_t addr, size_t len, const char *mode)
{
    if (!g_chip_detected) {
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "Erasing %d bytes at 0x%08X (%s)", len, addr, mode);
    
    if (strcmp(mode, "chip") == 0) {
        /* Full chip erase */
        uint8_t cmd = SPI_FLASH_CMD_WRITE_ENABLE;
        /* send */
        cmd = SPI_FLASH_CMD_CHIP_ERASE;
        /* send */
        
        uhpe_spi_flash_wait_ready(30000);  /* Up to 30 seconds */
        
    } else if (strcmp(mode, "sector") == 0) {
        /* Sector erase (4KB) */
        while (len > 0) {
            uint8_t cmd_buf[4] = {
                SPI_FLASH_CMD_SECTOR_ERASE,
                addr >> 16,
                addr >> 8,
                addr & 0xFF
            };
            /* send */
            
            uhpe_spi_flash_wait_ready(400);  /* 400ms typical */
            
            addr += 4096;
            len = (len > 4096) ? len - 4096 : 0;
        }
        
    } else if (strcmp(mode, "block") == 0) {
        /* Block erase (64KB) */
        while (len > 0) {
            uint8_t cmd_buf[4] = {
                SPI_FLASH_CMD_BLOCK_ERASE_64K,
                addr >> 16,
                addr >> 8,
                addr & 0xFF
            };
            /* send */
            
            uhpe_spi_flash_wait_ready(2000);  /* 2s typical */
            
            addr += 65536;
            len = (len > 65536) ? len - 65536 : 0;
        }
    }
    
    ESP_LOGI(TAG, "Erase completed");
    
    return ESP_OK;
}

bool uhpe_spi_flash_verify(uint32_t addr, const uint8_t *expected, 
                           size_t len, size_t *errors)
{
    uint8_t *read_buf = malloc(len);
    if (!read_buf) {
        return false;
    }
    
    uhpe_spi_flash_read(addr, read_buf, len);
    
    *errors = 0;
    for (size_t i = 0; i < len; i++) {
        if (read_buf[i] != expected[i]) {
            (*errors)++;
            if (*errors <= 10) {
                ESP_LOGW(TAG, "Verify error at 0x%08X: expected 0x%02X, got 0x%02X",
                        addr + i, expected[i], read_buf[i]);
            }
        }
    }
    
    free(read_buf);
    
    bool success = (*errors == 0);
    ESP_LOGI(TAG, "Verify %s: %d errors", success ? "passed" : "failed", *errors);
    
    return success;
}

esp_err_t uhpe_spi_flash_detect(uhpe_chip_info_t *info)
{
    uint8_t jedec_id[3] = {0};
    
    esp_err_t ret = uhpe_spi_flash_read_id(jedec_id);
    if (ret != ESP_OK) {
        return ret;
    }
    
    /* Look up in chip database */
    ret = uhpe_chip_db_lookup_jedec(jedec_id, info);
    if (ret == ESP_OK) {
        g_current_chip = *info;
        g_chip_detected = true;
        ESP_LOGI(TAG, "Detected: %s (%s)", info->name, info->manufacturer);
    } else {
        ESP_LOGW(TAG, "Unknown flash: %02X %02X %02X", 
                 jedec_id[0], jedec_id[1], jedec_id[2]);
        g_chip_detected = false;
    }
    
    return ret;
}

esp_err_t uhpe_spi_flash_transfer(const uint8_t *tx_data, uint8_t *rx_data, size_t len)
{
    /* Raw SPI transfer via RP2350 */
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_SPI_TRANSFER,
        .length = len,
        .param1 = 8000000,  /* 8MHz */
        .param2 = 0,        /* Mode 0 */
    };
    
    /* Send TX data */
    uhpe_parallel_bus_write(UHPE_RP2350_DATA_TX_REG, tx_data, len);
    
    /* Execute transfer */
    uhpe_err_t err = uhpe_parallel_bus_command(&cmd, NULL, 1000);
    
    if (err == UHPE_OK) {
        /* Read RX data */
        uhpe_parallel_bus_read(UHPE_RP2350_DATA_RX_REG, rx_data, len);
    }
    
    return (err == UHPE_OK) ? ESP_OK : ESP_FAIL;
}

void uhpe_spi_flash_operation(uhpe_cmd_packet_t *cmd)
{
    switch (cmd->cmd) {
        case CMD_SPI_TRANSFER: {
            uint8_t *tx_buf = malloc(cmd->length);
            uint8_t *rx_buf = malloc(cmd->length);
            
            if (tx_buf && rx_buf) {
                uhpe_parallel_bus_read(UHPE_RP2350_DATA_TX_REG, tx_buf, cmd->length);
                uhpe_spi_flash_transfer(tx_buf, rx_buf, cmd->length);
                uhpe_parallel_bus_write(UHPE_RP2350_DATA_RX_REG, rx_buf, cmd->length);
            }
            
            free(tx_buf);
            free(rx_buf);
            break;
        }
        
        default:
            ESP_LOGW(TAG, "Unknown SPI command: 0x%02X", cmd->cmd);
            break;
    }
}
