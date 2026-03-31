/**
 * @file uhpe_safety.h
 * @brief UHPEngine Safety Monitoring System
 * @version 1.0.0
 * 
 * This module implements safety monitoring including:
 * - Voltage monitoring
 * - Current monitoring
 * - Short circuit detection
 * - Pre-operation safety checks
 */

#ifndef __UHPE_SAFETY_H__
#define __UHPE_SAFETY_H__

#include <stdint.h>
#include <stdbool.h>
#include "uhpe_types.h"

/**
 * @brief Initialize safety monitoring system
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_safety_init(void);

/**
 * @brief Start safety monitoring
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_safety_start(void);

/**
 * @brief Stop safety monitoring
 */
void uhpe_safety_stop(void);

/**
 * @brief Get current safety status
 * @param data Pointer to safety data structure
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_safety_get_status(uhpe_safety_data_t *data);

/**
 * @brief Check if safety system is OK
 * @return true if safe, false if fault detected
 */
bool uhpe_safety_is_ok(void);

/**
 * @brief Emergency shutdown - disable all outputs
 */
void uhpe_safety_emergency_shutdown(void);

/**
 * @brief Run pre-operation safety check
 * @return uhpe_err_t Error code (UHPE_OK if passed)
 */
uhpe_err_t uhpe_safety_preop_check(void);

/**
 * @brief Test individual pin for shorts
 * @param pin Pin index (0-15)
 * @return true if pin is OK, false if short detected
 */
bool uhpe_safety_test_pin(uint8_t pin);

/**
 * @brief Set target voltage
 * @param voltage_mv Voltage in millivolts
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_safety_set_voltage(uint16_t voltage_mv);

/**
 * @brief Enable/disable VPP
 * @param enable True to enable VPP
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_safety_set_vpp(bool enable);

/**
 * @brief Read current from INA219
 * @param current_ma Pointer to store current in mA
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_safety_read_current(int16_t *current_ma);

/**
 * @brief Read voltage from ADC
 * @param voltage_mv Pointer to store voltage in mV
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_safety_read_voltage(uint16_t *voltage_mv);

/**
 * @brief Safety callback type
 */
typedef void (*uhpe_safety_callback_t)(const uhpe_safety_data_t *data, void *user_data);

/**
 * @brief Register safety callback
 * @param callback Callback function
 * @param user_data User data passed to callback
 * @return uhpe_err_t Error code
 */
uhpe_err_t uhpe_safety_register_callback(
    uhpe_safety_callback_t callback,
    void *user_data
);

/**
 * @brief Get last error string
 * @return Error description string
 */
const char* uhpe_safety_get_last_error(void);

#endif /* __UHPE_SAFETY_H__ */
