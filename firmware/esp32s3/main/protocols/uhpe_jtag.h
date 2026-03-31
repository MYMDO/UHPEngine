/**
 * @file uhpe_jtag.h
 * @brief JTAG Programming Interface
 * @version 1.0.0
 */

#ifndef __UHPE_JTAG_H__
#define __UHPE_JTAG_H__

#include "uhpe_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define JTAG_MAX_DEVICES       8
#define JTAG_IR_LEN_MAX       8

typedef enum {
    JTAG_TAP_RESET      = 0,
    JTAG_TAP_IDLE       = 1,
    JTAG_TAP_SELECT_DR  = 2,
    JTAG_TAP_CAPTURE_DR = 3,
    JTAG_TAP_SHIFT_DR   = 4,
    JTAG_TAP_EXIT1_DR   = 5,
    JTAG_TAP_PAUSE_DR   = 6,
    JTAG_TAP_EXIT2_DR   = 7,
    JTAG_TAP_UPDATE_DR  = 8,
    JTAG_TAP_SELECT_IR  = 9,
    JTAG_TAP_CAPTURE_IR = 10,
    JTAG_TAP_SHIFT_IR   = 11,
    JTAG_TAP_EXIT1_IR   = 12,
    JTAG_TAP_PAUSE_IR   = 13,
    JTAG_TAP_EXIT2_IR   = 14,
    JTAG_TAP_UPDATE_IR  = 15,
} jtag_tap_state_t;

typedef struct {
    uint32_t idcode;
    uint8_t ir_length;
    uint8_t ir_mask[JTAG_IR_LEN_MAX];
    char name[32];
} jtag_device_info_t;

typedef struct {
    uint8_t tms_pin;
    uint8_t tck_pin;
    uint8_t tdi_pin;
    uint8_t tdo_pin;
    uint8_t trst_pin;
    uint32_t freq_hz;
    uint8_t device_count;
    jtag_device_info_t devices[JTAG_MAX_DEVICES];
} uhpe_jtag_config_t;

esp_err_t uhpe_jtag_init(const uhpe_jtag_config_t *config);
esp_err_t uhpe_jtag_deinit(void);
esp_err_t uhpe_jtag_connect(void);
esp_err_t uhpe_jtag_disconnect(void);
bool uhpe_jtag_is_connected(void);
esp_err_t uhpe_jtag_tap_reset(void);
esp_err_t uhpe_jtag_goto_state(jtag_tap_state_t state);
esp_err_t uhpe_jtag_ir_shift(uint8_t *ir_out, const uint8_t *ir_in, size_t bits);
esp_err_t uhpe_jtag_dr_shift(uint8_t *dr_out, const uint8_t *dr_in, size_t bits);
esp_err_t uhpe_jtag_scan_chain(uint8_t *idcodes, size_t *count);
esp_err_t uhpe_jtag_clock(uint32_t tms_pattern, uint32_t tdi_pattern, size_t cycles);
esp_err_t uhpe_jtag_execute(uint32_t address, const uint8_t *data, size_t len);
esp_err_t uhpe_jtag_read_idcodes(uint32_t *idcodes, size_t *count);
void uhpe_jtag_operation(uhpe_cmd_packet_t *cmd);

#ifdef __cplusplus
}
#endif

#endif /* __UHPE_JTAG_H__ */
