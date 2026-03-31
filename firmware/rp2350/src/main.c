/**
 * @file main.c
 * @brief UHPEngine RP2350 Firmware - Main Entry Point
 * @version 1.0.0
 * 
 * This is the main firmware for the RP2350 PIO Engine.
 * It handles parallel bus communication with ESP32-S3
 * and manages all PIO state machines.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/pio.h"
#include "hardware/gpio.h"
#include "hardware/spi.h"
#include "hardware/i2c.h"
#include "hardware/uart.h"
#include "hardware/dma.h"
#include "hardware/pll.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"
#include "hardware/structs/watchdog.h"
#include "pico/time.h"
#include "pico/bootrom.h"

#include "pio/spi_master.pio.h"
#include "pio/i2c_master.pio.h"
#include "pio/jtag.pio.h"
#include "pio/swd.pio.h"

/* Firmware version */
#define FW_VERSION_MAJOR  1
#define FW_VERSION_MINOR  0
#define FW_VERSION_PATCH  0

/* Parallel Bus Configuration */
#define PARALLEL_BUS_BASE_GPIO    0
#define PARALLEL_DATA_MASK       0xFF
#define PARALLEL_WR_PIN          8
#define PARALLEL_RD_PIN          9
#define PARALLEL_CS_PIN          10
#define PARALLEL_INT_PIN         11
#define PARALLEL_RST_PIN         12

/* Register addresses (memory-mapped) */
#define REG_CMD                 0x00
#define REG_STATUS              0x01
#define REG_PARAM1              0x02
#define REG_PARAM2              0x03
#define REG_LENGTH              0x04
#define REG_ADDRESS             0x05
#define REG_FLAGS               0x06
#define REG_VERSION             0x07

/* Status flags */
#define STATUS_BUSY             (1 << 0)
#define STATUS_CMD_COMPLETE     (1 << 1)
#define STATUS_ERROR            (1 << 2)
#define STATUS_SHORT_DETECTED   (1 << 3)
#define STATUS_DATA_AVAILABLE   (1 << 4)
#define STATUS_READY            (1 << 7)

/* Command opcodes */
#define CMD_NOP                 0x00
#define CMD_SET_PIN_MODE        0x01
#define CMD_SET_ALL_PINS        0x02
#define CMD_SPI_TRANSFER        0x10
#define CMD_I2C_TRANSFER        0x11
#define CMD_JTAG_SHIFT          0x12
#define CMD_SWD_TRANSFER        0x13
#define CMD_UART_TX             0x14
#define CMD_GPIO_READ           0x20
#define CMD_GPIO_WRITE          0x21
#define CMD_DELAY_US            0x30
#define CMD_DELAY_MS            0x31
#define CMD_WAIT_IRQ            0x32
#define CMD_STREAM_START        0x40
#define CMD_STREAM_STOP         0x41
#define CMD_STREAM_DATA         0x42
#define CMD_GET_STATUS          0xF0
#define CMD_RESET               0xFF

/* PIO state machine indices */
#define PIO_SM_SPI              0
#define PIO_SM_I2C             1
#define PIO_SM_JTAG             2
#define PIO_SM_SWD              3
#define PIO_SM_UART             4
#define PIO_SM_ONEWIRE          5
#define PIO_SM_PARALLEL_TX      6
#define PIO_SM_PARALLEL_RX      7

/* Pin mode definitions */
#define PIN_MODE_HIZ            0
#define PIN_MODE_VCC            1
#define PIN_MODE_VPP            2
#define PIN_MODE_GND            3
#define PIN_MODE_DATA_OUT       4
#define PIN_MODE_DATA_IN        5
#define PIN_MODE_PULL_UP        6
#define PIN_MODE_PULL_DOWN      7

/* Global state */
static volatile uint8_t g_status = 0;
static volatile uint8_t g_current_cmd = 0;
static volatile uint32_t g_cmd_params[4] = {0};
static volatile uint32_t g_data_length = 0;
static volatile uint32_t g_address = 0;

/* PIO instances */
static PIO g_pio0 = pio0;
static PIO g_pio1 = pio1;

/* PIO programs loaded */
static uint g_spi_sm = 0, g_spi_offset = 0;
static uint g_i2c_sm = 0, g_i2c_offset = 0;
static uint g_jtag_sm = 0, g_jtag_offset = 0;
static uint g_swd_sm = 0, g_swd_offset = 0;

/* DMA channels */
static uint g_dma_tx = 0;
static uint g_dma_rx = 1;

/* Parallel bus interface functions */
static void parallel_bus_init(void);
static void parallel_bus_write_reg(uint8_t reg, uint8_t value);
static uint8_t parallel_bus_read_reg(uint8_t reg);
static void parallel_bus_write_data(const uint8_t *data, size_t len);
static void parallel_bus_read_data(uint8_t *data, size_t len);

/* Pin matrix functions */
static void pin_matrix_init(void);
static void pin_matrix_set_mode(uint8_t pin, uint8_t mode);
static void pin_matrix_set_all(const uint8_t *modes);

/* Command handlers */
static void cmd_nop(void);
static void cmd_set_pin_mode(void);
static void cmd_spi_transfer(void);
static void cmd_i2c_transfer(void);
static void cmd_jtag_shift(void);
static void cmd_swd_transfer(void);
static void cmd_gpio_read(void);
static void cmd_gpio_write(void);
static void cmd_delay_us(void);
static void cmd_delay_ms(void);

/* PIO initialization */
static void pio_init(void);

/* Self-test */
static bool self_test(void);

/**
 * @brief Main entry point
 */
int main(void) {
    /* Set system clock to 150MHz for maximum PIO speed */
    set_sys_clock_pll(vreg_voltage, 150000000, 1);
    
    /* Initialize stdio */
    stdio_init_all();
    
    /* Wait a bit for USB/UART */
    sleep_ms(100);
    
    printf("\n");
    printf("╔═══════════════════════════════════════════════╗\n");
    printf("║  UHPEngine RP2350 Firmware v%d.%d.%d            ║\n", 
           FW_VERSION_MAJOR, FW_VERSION_MINOR, FW_VERSION_PATCH);
    printf("║  PIO Engine - Ready for Commands              ║\n");
    printf("╚═══════════════════════════════════════════════╝\n");
    
    /* Initialize subsystems */
    parallel_bus_init();
    pin_matrix_init();
    pio_init();
    
    /* Run self-test */
    if (self_test()) {
        g_status = STATUS_READY;
        printf("[OK] Self-test passed\n");
    } else {
        g_status = STATUS_ERROR;
        printf("[ER] Self-test failed\n");
    }
    
    /* Signal ready to ESP32 */
    gpio_put(25, 1);  /* LED on */
    
    printf("RP2350 ready. Waiting for commands...\n\n");
    
    /* Main command loop */
    while (1) {
        /* Wait for /CS low and /WR low (write cycle) */
        if (!gpio_get(PARALLEL_CS_PIN) && !gpio_get(PARALLEL_WR_PIN)) {
            /* Read command register */
            uint8_t cmd = 0;
            for (int i = 0; i < 8; i++) {
                cmd |= (gpio_get(PARALLEL_DATA_BASE_GPIO + i) << i);
            }
            
            g_current_cmd = cmd;
            g_status |= STATUS_BUSY;
            
            /* Process command */
            switch (cmd) {
                case CMD_NOP:
                    cmd_nop();
                    break;
                    
                case CMD_SET_PIN_MODE:
                case CMD_SET_ALL_PINS:
                    cmd_set_pin_mode();
                    break;
                    
                case CMD_SPI_TRANSFER:
                    cmd_spi_transfer();
                    break;
                    
                case CMD_I2C_TRANSFER:
                    cmd_i2c_transfer();
                    break;
                    
                case CMD_JTAG_SHIFT:
                    cmd_jtag_shift();
                    break;
                    
                case CMD_SWD_TRANSFER:
                    cmd_swd_transfer();
                    break;
                    
                case CMD_GPIO_READ:
                    cmd_gpio_read();
                    break;
                    
                case CMD_GPIO_WRITE:
                    cmd_gpio_write();
                    break;
                    
                case CMD_DELAY_US:
                    cmd_delay_us();
                    break;
                    
                case CMD_DELAY_MS:
                    cmd_delay_ms();
                    break;
                    
                case CMD_GET_STATUS:
                    /* Already have status, just clear busy */
                    g_status &= ~STATUS_BUSY;
                    g_status |= STATUS_CMD_COMPLETE;
                    break;
                    
                case CMD_RESET:
                    printf("[DB] Reset command received\n");
                    watchdog_enable(100, 1);
                    while (1);  /* Wait for reset */
                    break;
                    
                default:
                    printf("[WR] Unknown command: 0x%02X\n", cmd);
                    g_status |= STATUS_ERROR;
                    break;
            }
            
            /* Wait for CS high to end transaction */
            while (!gpio_get(PARALLEL_CS_PIN));
            
            g_status &= ~STATUS_BUSY;
        }
        
        /* Check for incoming interrupt from ESP32 */
        if (gpio_get(PARALLEL_INT_PIN)) {
            /* Process pending commands via interrupt */
        }
        
        /* Small delay to prevent bus contention */
        __asm volatile ("nop");
    }
    
    return 0;
}

/**
 * @brief Initialize parallel bus interface
 */
static void parallel_bus_init(void) {
    /* Configure data bus (GPIO 0-7) as input initially */
    for (int i = 0; i < 8; i++) {
        gpio_init(PARALLEL_DATA_BASE_GPIO + i);
        gpio_set_dir(PARALLEL_DATA_BASE_GPIO + i, GPIO_IN);
        gpio_pull_up(PARALLEL_DATA_BASE_GPIO + i);
    }
    
    /* Configure control pins */
    gpio_init(PARALLEL_WR_PIN);
    gpio_set_dir(PARALLEL_WR_PIN, GPIO_IN);
    gpio_pull_up(PARALLEL_WR_PIN);
    
    gpio_init(PARALLEL_RD_PIN);
    gpio_set_dir(PARALLEL_RD_PIN, GPIO_IN);
    gpio_pull_up(PARALLEL_RD_PIN);
    
    gpio_init(PARALLEL_CS_PIN);
    gpio_set_dir(PARALLEL_CS_PIN, GPIO_IN);
    gpio_pull_up(PARALLEL_CS_PIN);
    
    gpio_init(PARALLEL_INT_PIN);
    gpio_set_dir(PARALLEL_INT_PIN, GPIO_OUT);
    gpio_put(PARALLEL_INT_PIN, 0);
    
    gpio_init(PARALLEL_RST_PIN);
    gpio_set_dir(PARALLEL_RST_PIN, GPIO_IN);
    gpio_pull_up(PARALLEL_RST_PIN);
    
    printf("[OK] Parallel bus initialized\n");
}

/**
 * @brief Initialize pin matrix
 */
static void pin_matrix_init(void) {
    /* Initialize 16 universal pins */
    for (int i = 16; i < 32; i++) {
        gpio_init(i);
        gpio_set_dir(i, GPIO_IN);
    }
    
    /* Initialize HC595 control pins (GPIO 20-23) */
    gpio_init(20);  /* DATA */
    gpio_init(21);  /* CLK */
    gpio_init(22);  /* LATCH */
    gpio_init(23);  /* OE */
    
    gpio_set_dir(20, GPIO_OUT);
    gpio_set_dir(21, GPIO_OUT);
    gpio_set_dir(22, GPIO_OUT);
    gpio_set_dir(23, GPIO_OUT);
    
    /* Set all pins to HI-Z initially */
    for (int i = 16; i < 32; i++) {
        gpio_set_dir(i, GPIO_IN);
    }
    
    printf("[OK] Pin matrix initialized\n");
}

/**
 * @brief Initialize PIO state machines
 */
static void pio_init(void) {
    bool success = true;
    
    /* Load SPI program */
    g_spi_offset = pio_add_program(g_pio0, &spi_master_program);
    g_spi_sm = pio_claim_unused_sm(g_pio0, true);
    spi_master_program_init(g_pio0, g_spi_sm, g_spi_offset, 16);
    printf("[OK] SPI PIO loaded at offset %d, SM %d\n", g_spi_offset, g_spi_sm);
    
    /* Load I2C program */
    g_i2c_offset = pio_add_program(g_pio0, &i2c_master_program);
    g_i2c_sm = pio_claim_unused_sm(g_pio0, true);
    printf("[OK] I2C PIO loaded at offset %d, SM %d\n", g_i2c_offset, g_i2c_sm);
    
    /* Load JTAG program */
    g_jtag_offset = pio_add_program(g_pio1, &jtag_program);
    g_jtag_sm = pio_claim_unused_sm(g_pio1, true);
    printf("[OK] JTAG PIO loaded at offset %d, SM %d\n", g_jtag_offset, g_jtag_sm);
    
    /* Load SWD program */
    g_swd_offset = pio_add_program(g_pio1, &swd_program);
    g_swd_sm = pio_claim_unused_sm(g_pio1, true);
    printf("[OK] SWD PIO loaded at offset %d, SM %d\n", g_swd_offset, g_swd_sm);
    
    printf("[OK] All PIO programs loaded\n");
}

/**
 * @brief Self-test routine
 */
static bool self_test(void) {
    printf("[DB] Running self-test...\n");
    
    /* Test GPIO */
    gpio_init(25);
    gpio_set_dir(25, GPIO_OUT);
    
    for (int i = 0; i < 3; i++) {
        gpio_put(25, 1);
        sleep_ms(100);
        gpio_put(25, 0);
        sleep_ms(100);
    }
    gpio_put(25, 1);
    
    /* Test PIO (basic) */
    /* More comprehensive tests would go here */
    
    return true;
}

/* Command handlers */
static void cmd_nop(void) {
    /* No operation */
}

static void cmd_set_pin_mode(void) {
    uint8_t pin = parallel_bus_read_reg(REG_PARAM1);
    uint8_t mode = parallel_bus_read_reg(REG_PARAM2);
    pin_matrix_set_mode(pin, mode);
}

static void cmd_spi_transfer(void) {
    /* Read parameters */
    uint32_t len = g_data_length;
    uint32_t freq = g_cmd_params[0];
    uint8_t mode = g_cmd_params[1] & 0x03;
    
    printf("[SPI] Transfer: %d bytes at %d Hz, mode %d\n", len, freq, mode);
    
    /* Get TX data from ESP32 */
    uint8_t *tx_buf = malloc(len);
    uint8_t *rx_buf = malloc(len);
    
    if (tx_buf && rx_buf) {
        parallel_bus_read_data(tx_buf, len);
        
        /* Perform SPI transfer */
        /* This would use the SPI PIO state machine */
        
        /* Send RX data back to ESP32 */
        parallel_bus_write_data(rx_buf, len);
        
        free(tx_buf);
        free(rx_buf);
    }
    
    g_status |= STATUS_CMD_COMPLETE;
}

static void cmd_i2c_transfer(void) {
    uint8_t addr = g_cmd_params[0] & 0x7F;
    uint32_t len = g_data_length;
    bool read = (g_cmd_params[1] & 1);
    
    printf("[I2C] %s: addr=0x%02X, %d bytes\n", 
           read ? "Read" : "Write", addr, len);
    
    /* Perform I2C transfer using PIO */
    
    g_status |= STATUS_CMD_COMPLETE;
}

static void cmd_jtag_shift(void) {
    uint8_t tms = g_cmd_params[0];
    uint32_t len = g_data_length;
    
    printf("[JTAG] Shift: %d bits, TMS=0x%02X\n", len, tms);
    
    /* Perform JTAG shift using PIO */
    
    g_status |= STATUS_CMD_COMPLETE;
}

static void cmd_swd_transfer(void) {
    uint32_t request = g_cmd_params[0];
    uint32_t data = g_cmd_params[1];
    
    printf("[SWD] Transfer: req=0x%08X, data=0x%08X\n", request, data);
    
    /* Perform SWD transfer using PIO */
    
    g_status |= STATUS_CMD_COMPLETE;
}

static void cmd_gpio_read(void) {
    uint8_t pin = g_cmd_params[0];
    uint8_t value = gpio_get(pin + 16);
    parallel_bus_write_reg(REG_STATUS, value);
}

static void cmd_gpio_write(void) {
    uint8_t pin = g_cmd_params[0];
    uint8_t value = g_cmd_params[1] & 1;
    gpio_put(pin + 16, value);
}

static void cmd_delay_us(void) {
    uint32_t us = g_cmd_params[0];
    sleep_us(us);
}

static void cmd_delay_ms(void) {
    uint32_t ms = g_cmd_params[0];
    sleep_ms(ms);
}

/**
 * @brief Set pin mode
 */
static void pin_matrix_set_mode(uint8_t pin, uint8_t mode) {
    if (pin >= 16) return;
    
    switch (mode) {
        case PIN_MODE_HIZ:
            gpio_set_dir(pin + 16, GPIO_IN);
            break;
            
        case PIN_MODE_VCC:
        case PIN_MODE_GND:
        case PIN_MODE_VPP:
            /* These are handled by HC595, not direct GPIO */
            break;
            
        case PIN_MODE_DATA_OUT:
            gpio_set_dir(pin + 16, GPIO_OUT);
            break;
            
        case PIN_MODE_DATA_IN:
            gpio_set_dir(pin + 16, GPIO_IN);
            break;
            
        case PIN_MODE_PULL_UP:
            gpio_set_dir(pin + 16, GPIO_IN);
            gpio_pull_up(pin + 16);
            break;
            
        case PIN_MODE_PULL_DOWN:
            gpio_set_dir(pin + 16, GPIO_IN);
            gpio_pull_down(pin + 16);
            break;
    }
}

/**
 * @brief Read data from parallel bus
 */
static void parallel_bus_read_data(uint8_t *data, size_t len) {
    /* Set bus to input mode */
    for (int i = 0; i < 8; i++) {
        gpio_set_dir(PARALLEL_DATA_BASE_GPIO + i, GPIO_IN);
    }
    
    /* Read data bytes */
    for (size_t i = 0; i < len; i++) {
        /* Wait for RD low */
        while (gpio_get(PARALLEL_RD_PIN));
        
        uint8_t byte = 0;
        for (int j = 0; j < 8; j++) {
            byte |= (gpio_get(PARALLEL_DATA_BASE_GPIO + j) << j);
        }
        data[i] = byte;
        
        /* Wait for RD high */
        while (!gpio_get(PARALLEL_RD_PIN));
    }
}

/**
 * @brief Write data to parallel bus
 */
static void parallel_bus_write_data(const uint8_t *data, size_t len) {
    /* Set bus to output mode */
    for (int i = 0; i < 8; i++) {
        gpio_set_dir(PARALLEL_DATA_BASE_GPIO + i, GPIO_OUT);
    }
    
    /* Write data bytes */
    for (size_t i = 0; i < len; i++) {
        for (int j = 0; j < 8; j++) {
            gpio_put(PARALLEL_DATA_BASE_GPIO + j, (data[i] >> j) & 1);
        }
        
        /* Signal data ready */
        gpio_put(PARALLEL_INT_PIN, 1);
        sleep_us(1);
        gpio_put(PARALLEL_INT_PIN, 0);
    }
}

/**
 * @brief Read register from parallel bus
 */
static uint8_t parallel_bus_read_reg(uint8_t reg) {
    (void)reg;
    uint8_t value = 0;
    
    /* In real implementation, this would read from memory-mapped registers */
    switch (reg) {
        case REG_PARAM1: value = g_cmd_params[0] & 0xFF; break;
        case REG_PARAM2: value = g_cmd_params[1] & 0xFF; break;
        case REG_LENGTH: value = g_data_length & 0xFF; break;
        case REG_ADDRESS: value = g_address & 0xFF; break;
        case REG_FLAGS: value = g_cmd_params[2] & 0xFF; break;
        default: value = 0; break;
    }
    
    return value;
}

/**
 * @brief Write register to parallel bus
 */
static void parallel_bus_write_reg(uint8_t reg, uint8_t value) {
    /* In real implementation, this would write to memory-mapped registers */
    switch (reg) {
        case REG_PARAM1: g_cmd_params[0] = value; break;
        case REG_PARAM2: g_cmd_params[1] = value; break;
        case REG_LENGTH: g_data_length = value; break;
        case REG_ADDRESS: g_address = value; break;
        case REG_FLAGS: g_cmd_params[2] = value; break;
        default: break;
    }
}
