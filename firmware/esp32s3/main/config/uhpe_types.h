/**
 * @file uhpe_types.h
 * @brief UHPEngine - Core data types and structures
 * @version 1.0.0
 */

#ifndef __UHPE_TYPES_H__
#define __UHPE_TYPES_H__

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* Error codes (duplicated here to avoid circular dependency with config) */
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

/* System status */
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
    UHPE_STATUS_TARGET_ERROR      = 9,
    UHPE_STATUS_UPDATING         = 10,
} uhpe_status_t;

/* Command Packet - sent from ESP32 to RP2350 */
typedef struct {
    uint8_t     cmd;           /* Command opcode */
    uint8_t     pin_start;     /* Start pin index */
    uint8_t     pin_count;     /* Number of pins */
    uint8_t     flags;         /* Command flags */
    uint32_t    param1;        /* Protocol-specific parameter 1 */
    uint32_t    param2;        /* Protocol-specific parameter 2 */
    uint32_t    length;        /* Data length */
    uint32_t    address;       /* Target address */
} __attribute__((packed)) uhpe_cmd_packet_t;

/* Response Packet - received from RP2350 */
typedef struct {
    uint8_t     status;        /* Status code */
    uint8_t     flags;         /* Response flags */
    uint16_t    reserved;      /* Reserved */
    uint32_t    bytes_rcvd;    /* Bytes received */
    uint32_t    timestamp;     /* Timestamp */
    uint32_t    error_code;    /* Error code if any */
} __attribute__((packed)) uhpe_rsp_packet_t;

/* Pin State Definition */
typedef struct {
    uint8_t     mode;          /* Pin mode (VCC, GND, DATA, etc.) */
    uint8_t     voltage_mv;     /* Voltage in millivolts (for VCC/VPP) */
    uint8_t     direction;     /* Direction for DATA mode */
    uint8_t     pull_mode;     /* Pull resistor setting */
} __attribute__((packed)) uhpe_pin_state_t;

/* Pin Matrix Configuration */
#define UHPE_MAX_PINS 16
typedef struct {
    uhpe_pin_state_t  pins[UHPE_MAX_PINS];
    uint8_t           pin_count;
    uint8_t           voltage_mv;
    uint8_t           reserved[2];
} __attribute__((packed)) uhpe_pin_matrix_t;

/* SPI Configuration */
typedef struct {
    uint32_t    freq_hz;          /* Clock frequency in Hz */
    uint8_t     mode;             /* SPI mode (0-3) */
    uint8_t     bit_order;        /* 0=MSB first, 1=LSB first */
    uint16_t    dummy_cycles;     /* Dummy cycles for fast read */
    uint8_t     pins_cs;          /* CS pin index */
    uint8_t     pins_mosi;        /* MOSI pin index */
    uint8_t     pins_miso;        /* MISO pin index */
    uint8_t     pins_sck;         /* SCK pin index */
} uhpe_spi_config_t;

/* I2C Configuration */
typedef struct {
    uint32_t    freq_hz;          /* Clock frequency in Hz */
    uint16_t    device_addr;      /* I2C device address (7-bit) */
    uint8_t     timeout_ms;       /* Timeout in milliseconds */
    bool        ten_bit_addr;     /* 10-bit address mode */
    bool        no_ack;           /* No acknowledge mode */
} uhpe_i2c_config_t;

/* JTAG Configuration */
typedef struct {
    uint32_t    freq_hz;          /* TCK frequency in Hz */
    uint8_t     pins_tms;         /* TMS pin index */
    uint8_t     pins_tck;         /* TCK pin index */
    uint8_t     pins_tdi;         /* TDI pin index */
    uint8_t     pins_tdo;         /* TDO pin index */
    uint8_t     pins_trst;        /* TRST pin index */
} uhpe_jtag_config_t;

/* SWD Configuration */
typedef struct {
    uint32_t    freq_hz;          /* SWCLK frequency in Hz */
    uint8_t     pins_swdio;       /* SWDIO pin index */
    uint8_t     pins_swclk;       /* SWCLK pin index */
    uint8_t     pins_nreset;      /* nRESET pin index */
} uhpe_swd_config_t;

/* UART Configuration */
typedef struct {
    uint32_t    baudrate;         /* Baud rate */
    uint8_t     data_bits;       /* 5-9 data bits */
    uint8_t     stop_bits;       /* 1 or 2 stop bits */
    uint8_t     parity;          /* 0=none, 1=odd, 2=even */
    uint8_t     pins_tx;         /* TX pin index */
    uint8_t     pins_rx;         /* RX pin index */
} uhpe_uart_config_t;

/* Chip Identification */
typedef struct {
    char        id[32];          /* Internal chip ID */
    char        name[64];         /* Chip name */
    char        manufacturer[32]; /* Manufacturer name */
    char        type[32];        /* Chip type */
    
    /* JEDEC ID (for flash) */
    uint8_t     jedec_id[4];     /* JEDEC ID bytes */
    
    /* Unique ID (if available) */
    uint8_t     has_unique_id;
    uint8_t     unique_id[16];
    
    /* Geometry */
    uint32_t    size_bytes;       /* Total size in bytes */
    uint32_t    page_size;        /* Page size */
    uint32_t    sector_size;      /* Sector size */
    uint32_t    block_size;       /* Block size */
    
    /* Voltage requirements */
    uint16_t    vcc_min_mv;      /* Minimum VCC in mV */
    uint16_t    vcc_max_mv;      /* Maximum VCC in mV */
    uint16_t    vpp_mv;          /* VPP voltage (0 if not needed) */
    uint16_t    max_current_ma;   /* Maximum current in mA */
    
    /* Protocol */
    uint8_t     protocol;         /* Protocol type */
    uint8_t     protocol_config[]; /* Protocol-specific config */
} uhpe_chip_info_t;

/* Flash Operation Result */
typedef struct {
    int32_t     error;
    uint32_t    bytes_transferred;
    uint32_t    duration_us;
    uint32_t    verify_errors;
} uhpe_flash_result_t;

/* System Status */
typedef struct {
    uhpe_status_t   status;
    uint8_t         rp2350_connected;
    uint8_t         rp2350_version[4];
    uint16_t        vcc_mv;
    uint16_t        current_ma;
    int16_t         temperature_c;
    uint8_t         safety_ok;
    uint8_t         target_present;
    uint32_t        uptime_seconds;
    uint32_t        total_operations;
    uint32_t        error_count;
} uhpe_system_status_t;

/* Safety Monitor Data */
typedef struct {
    uint16_t    vcc_measured_mv;
    uint16_t    vpp_measured_mv;
    uint16_t    current_ma;
    int16_t     temperature_c;
    bool        short_detected;
    uint8_t     short_pin;
    uint32_t    last_check_ms;
} uhpe_safety_data_t;

/* OTA Update Info */
typedef struct {
    char        current_version[16];
    char        latest_version[16];
    bool        update_available;
    uint32_t    esp32_size;
    uint32_t    rp2350_size;
    char        release_notes[512];
} uhpe_ota_info_t;

/* Adapter Information */
typedef struct {
    char        adapter_id[32];
    char        name[64];
    uint8_t     version;
    uint8_t     pin_count;
    uint16_t    max_voltage_mv;
    uint16_t    max_current_ma;
    bool        detected;
} uhpe_adapter_info_t;

/* Protocol Analyzer Data */
typedef struct {
    uint8_t     protocol;
    uint64_t    timestamp_us;
    uint8_t     data[256];
    size_t      data_len;
    uint8_t     direction;  /* 0=write, 1=read */
} uhpe_analyzer_sample_t;

#endif /* __UHPE_TYPES_H__ */
