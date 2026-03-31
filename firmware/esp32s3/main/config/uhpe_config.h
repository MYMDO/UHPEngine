/**
 * @file uhpe_config.h
 * @brief UHPEngine - Universal Hardware Programmer Engine
 * @version 1.0.0
 * 
 * Main configuration header for ESP32-S3 firmware
 */

#ifndef __UHPE_CONFIG_H__
#define __UHPE_CONFIG_H__

#include <sdkconfig.h>

/* Firmware Version */
#define UHPE_VERSION_MAJOR     1
#define UHPE_VERSION_MINOR     0
#define UHPE_VERSION_PATCH     0
#define UHPE_VERSION_STRING    "1.0.0"

/* Hardware Configuration */
#define UHPE_BOARD_REVISION    "v1.0"

/* GPIO Pin Assignments - Parallel Bus Interface */
#define UHPE_PARALLEL_BUS_BASE_GPIO     0
#define UHPE_PARALLEL_DATA_GPIO_START   0
#define UHPE_PARALLEL_DATA_GPIO_END     7
#define UHPE_PARALLEL_WR_GPIO           8
#define UHPE_PARALLEL_RD_GPIO           9
#define UHPE_PARALLEL_CS_GPIO          10
#define UHPE_PARALLEL_INT_GPIO         11
#define UHPE_PARALLEL_RST_GPIO         12

/* Power Management GPIOs */
#define UHPE_MC34063_SWITCH_GPIO       13
#define UHPE_VCC_SENSE_GPIO            14
#define UHPE_VPP_ENABLE_GPIO           15
#define UHPE_INA219_ALERT_GPIO         16

/* HC595 Control GPIOs */
#define UHPE_HC595_DATA_GPIO           17
#define UHPE_HC595_CLK_GPIO            18
#define UHPE_HC595_LATCH_GPIO          19
#define UHPE_HC595_OUTPUT_ENABLE_GPIO  20

/* Status LEDs */
#define UHPE_LED_STATUS_GPIO            21
#define UHPE_LED_ERROR_GPIO            22
#define UHPE_LED_COMMS_GPIO            23

/* Debug UART */
#define UHPE_DEBUG_UART_NUM            UART_NUM_1
#define UHPE_DEBUG_TX_GPIO             43
#define UHPE_DEBUG_RX_GPIO             44

/* USB UART */
#define UHPE_USB_UART_NUM              UART_NUM_0
#define UHPE_USB_TX_GPIO               USB_DM_GPIO
#define UHPE_USB_RX_GPIO               USB_DP_GPIO

/* I2C for INA219 and sensors */
#define UHPE_I2C_MASTER_NUM            I2C_NUM_0
#define UHPE_I2C_MASTER_SDA_GPIO       1
#define UHPE_I2C_MASTER_SCL_GPIO       2
#define UHPE_I2C_MASTER_FREQ_HZ        400000

/* SPI for external Flash */
#define UHPE_SPI_HOST                  SPI2_HOST
#define UHPE_SPI_MISO_GPIO            37
#define UHPE_SPI_MOSI_GPIO            35
#define UHPE_SPI_SCK_GPIO             36
#define UHPE_SPI_CS_FLASH_GPIO        34

/* Web Server */
#define UHPE_WEB_SERVER_PORT           80
#define UHPE_WEBSocket_PORT           81
#define UHPE_WEB_TASK_PRIORITY        5
#define UHPE_WEB_TASK_STACK_SIZE      8192

/* CLI */
#define UHPE_CLI_BUFFER_SIZE           1024
#define UHPE_CLI_HISTORY_SIZE         32

/* OTA Update */
#define UHPE_OTA_TASK_PRIORITY        4
#define UHPE_OTA_TASK_STACK_SIZE      8192
#define UHPE_GITHUB_REPO_OWNER        "uhpe"
#define UHPE_GITHUB_REPO_NAME         "uhpe-firmware"

/* Chip Database */
#define UHPE_CHIP_DB_MAX_ENTRIES      1024
#define UHPE_CHIP_DB_PARTITION_LABEL  "chipdb"
#define UHPE_CHIP_DB_STORAGE_PATH     "/spiffs/chips.json"

/* Communication */
#define UHPE_PARALLEL_BUS_TIMEOUT_MS   1000
#define UHPE_PARALLEL_FREQ_HZ         20000000
#define UHPE_CMD_QUEUE_SIZE            32
#define UHPE_DATA_BUFFER_SIZE          (64 * 1024)  /* 64KB buffer */

/* Safety Limits */
#define UHPE_MAX_VCC_VOLTAGE_MV       5500
#define UHPE_MIN_VCC_VOLTAGE_MV       1200
#define UHPE_VPP_VOLTAGE_MV           12000
#define UHPE_MAX_CURRENT_MA            500
#define UHPE_SHORT_CIRCUIT_THRESHOLD_MA  600
#define UHPE_SAFETY_CHECK_INTERVAL_MS  100

/* INA219 Configuration */
#define UHPE_INA219_I2C_ADDR          0x40
#define UHPE_INA219_SHUNT_MILLIOHM    100     /* 0.1 Ohm shunt */
#define UHPE_INA219_MAX_CURRENT_MA     3200

/* Parallel Bus Memory Map (RP2350 side) */
#define UHPE_RP2350_CMD_REG           0x0000
#define UHPE_RP2350_DATA_TX_REG       0x0100
#define UHPE_RP2350_DATA_RX_REG       0x0200
#define UHPE_RP2350_PIN_STATE_REG     0x0300
#define UHPE_RP2350_STATUS_REG        0x0400
#define UHPE_RP2350_CONFIG_REG        0x0500

/* Command Opcodes */
typedef enum {
    CMD_NOP               = 0x00,
    CMD_SET_PIN_MODE      = 0x01,
    CMD_SET_ALL_PINS      = 0x02,
    CMD_SPI_TRANSFER       = 0x10,
    CMD_I2C_TRANSFER      = 0x11,
    CMD_JTAG_SHIFT        = 0x12,
    CMD_SWD_TRANSFER      = 0x13,
    CMD_UART_TX           = 0x14,
    CMD_GPIO_READ         = 0x20,
    CMD_GPIO_WRITE        = 0x21,
    CMD_DELAY_US          = 0x30,
    CMD_DELAY_MS          = 0x31,
    CMD_WAIT_IRQ          = 0x32,
    CMD_STREAM_START      = 0x40,
    CMD_STREAM_STOP       = 0x41,
    CMD_STREAM_DATA       = 0x42,
    CMD_GET_STATUS        = 0xF0,
    CMD_RESET             = 0xFF,
} uhpe_cmd_opcode_t;

/* Pin States */
typedef enum {
    PIN_MODE_HIZ          = 0,
    PIN_MODE_VCC          = 1,
    PIN_MODE_VPP          = 2,
    PIN_MODE_GND          = 3,
    PIN_MODE_DATA_OUT     = 4,
    PIN_MODE_DATA_IN      = 5,
    PIN_MODE_PULL_UP      = 6,
    PIN_MODE_PULL_DOWN    = 7,
} uhpe_pin_mode_t;

/* System Status */
typedef enum {
    UHPE_STATUS_OK                = 0,
    UHPE_STATUS_INITIALIZING      = 1,
    UHPE_STATUS_RP2350_DETECTED   = 2,
    UHPE_STATUS_RP2350_ERROR      = 3,
    UHPE_STATUS_BUS_ERROR         = 4,
    UHPE_STATUS_SAFETY_TRIGGERED  = 5,
    UHPE_STATUS_SHORT_CIRCUIT     = 6,
    UHPE_STATUS_OVERCURRENT       = 7,
    UHPE_STATUS_OVERTEMP          = 8,
    UHPE_STATUS_TARGET_ERROR       = 9,
    UHPE_STATUS_UPDATING          = 10,
} uhpe_status_t;

/* RP2350 Status Flags */
typedef enum {
    RP2350_FLAG_BUSY              = (1 << 0),
    RP2350_FLAG_CMD_COMPLETE      = (1 << 1),
    RP2350_FLAG_ERROR             = (1 << 2),
    RP2350_FLAG_SHORT_DETECTED    = (1 << 3),
    RP2350_FLAG_DATA_AVAILABLE    = (1 << 4),
    RP2350_FLAG_INT_PENDING       = (1 << 5),
} rp2350_flags_t;

/* Error Codes */
typedef enum {
    UHPE_OK                       = 0,
    UHPE_ERR_INVALID_PARAM        = -1,
    UHPE_ERR_TIMEOUT              = -2,
    UHPE_ERR_BUS_ERROR            = -3,
    UHPE_ERR_NO_DEVICE            = -4,
    UHPE_ERR_TARGET_NOT_FOUND     = -5,
    UHPE_ERR_CHIP_ID_MISMATCH     = -6,
    UHPE_ERR_VERIFY_FAILED        = -7,
    UHPE_ERR_OPERATION_FAILED     = -8,
    UHPE_ERR_SAFETY_TRIGGERED     = -9,
    UHPE_ERR_SHORT_CIRCUIT        = -10,
    UHPE_ERR_OVERCURRENT          = -11,
    UHPE_ERR_OVERVOLTAGE          = -12,
    UHPE_ERR_UNDERVOLTAGE        = -13,
    UHPE_ERR_FLASH_ERROR          = -14,
    UHPE_ERR_NOT_SUPPORTED        = -15,
    UHPE_ERR_OUT_OF_MEMORY        = -16,
    UHPE_ERR_BUSY                 = -17,
} uhpe_err_t;

/* Voltage Presets (millivolts) */
typedef enum {
    VOLTAGE_1V2      = 1200,
    VOLTAGE_1V5      = 1500,
    VOLTAGE_1V8      = 1800,
    VOLTAGE_2V0      = 2000,
    VOLTAGE_2V5      = 2500,
    VOLTAGE_3V0      = 3000,
    VOLTAGE_3V3      = 3300,
    VOLTAGE_3V6      = 3600,
    VOLTAGE_5V0      = 5000,
} uhpe_voltage_t;

/* Protocol Types */
typedef enum {
    PROTOCOL_SPI      = 0,
    PROTOCOL_I2C      = 1,
    PROTOCOL_JTAG     = 2,
    PROTOCOL_SWD      = 3,
    PROTOCOL_UART     = 4,
    PROTOCOL_ONEWIRE  = 5,
    PROTOCOL_PARALLEL = 6,
} uhpe_protocol_t;

/* SPI Modes */
#define SPI_MODE_0  0  /* CPOL=0, CPHA=0 */
#define SPI_MODE_1  1  /* CPOL=0, CPHA=1 */
#define SPI_MODE_2  2  /* CPOL=1, CPHA=0 */
#define SPI_MODE_3  3  /* CPOL=1, CPHA=1 */

/* Debug Levels */
typedef enum {
    UHPE_LOG_ERROR   = 0,
    UHPE_LOG_WARN    = 1,
    UHPE_LOG_INFO    = 2,
    UHPE_LOG_DEBUG   = 3,
    UHPE_LOG_VERBOSE = 4,
} uhpe_log_level_t;

#ifndef likely
#define likely(x)   __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)
#endif

/* GCC attributes */
#define UHPE_PACKED __attribute__((packed))
#define UHPE_ALIGNED(n) __attribute__((aligned(n)))
#define UHPE_NOINLINE __attribute__((noinline))
#define UHPE_WEAK __attribute__((weak))

#endif /* __UHPE_CONFIG_H__ */
