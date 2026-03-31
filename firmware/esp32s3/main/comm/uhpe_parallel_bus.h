/**
 * @file uhpe_parallel_bus.h
 * @brief UHPEngine Parallel Bus Communication Driver
 * @version 1.0.0
 * 
 * This module implements the parallel bus communication between
 * ESP32-S3 (master) and RP2350 (slave).
 */

#ifndef __UHPE_PARALLEL_BUS_H__
#define __UHPE_PARALLEL_BUS_H__

#include <stdint.h>
#include <stdbool.h>
#include "uhpe_config.h"
#include "uhpe_types.h"

/**
 * @brief Initialize parallel bus interface
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_parallel_bus_init(void);

/**
 * @brief Deinitialize parallel bus interface
 */
void uhpe_parallel_bus_deinit(void);

/**
 * @brief Send command to RP2350 and wait for response
 * @param cmd Command packet
 * @param response Response packet (can be NULL)
 * @param timeout_ms Timeout in milliseconds
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_parallel_bus_command(
    const uhpe_cmd_packet_t *cmd,
    uhpe_rsp_packet_t *response,
    uint32_t timeout_ms
);

/**
 * @brief Write data to RP2350 memory
 * @param address RP2350 memory address
 * @param data Data buffer
 * @param length Data length
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_parallel_bus_write(
    uint16_t address,
    const uint8_t *data,
    size_t length
);

/**
 * @brief Read data from RP2350 memory
 * @param address RP2350 memory address
 * @param data Data buffer
 * @param length Data length
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_parallel_bus_read(
    uint16_t address,
    uint8_t *data,
    size_t length
);

/**
 * @brief Perform parallel bus self-test
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_parallel_bus_self_test(void);

/**
 * @brief Reset RP2350 via parallel bus
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_parallel_bus_reset_rp2350(void);

/**
 * @brief Get RP2350 status flags
 * @param flags Pointer to store flags
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_parallel_bus_get_flags(uint8_t *flags);

/**
 * @brief Check if RP2350 is connected
 * @return true if connected, false otherwise
 */
bool uhpe_parallel_bus_is_connected(void);

/**
 * @brief Set bus clock frequency
 * @param freq_hz Frequency in Hz
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_parallel_bus_set_frequency(uint32_t freq_hz);

#endif /* __UHPE_PARALLEL_BUS_H__ */
