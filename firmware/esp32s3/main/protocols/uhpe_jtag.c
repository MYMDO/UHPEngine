/**
 * @file uhpe_jtag.c
 * @brief JTAG Programming Implementation
 * @version 1.0.0
 */

#include <string.h>
#include "uhpe_jtag.h"
#include "uhpe_config.h"
#include "uhpe_parallel_bus.h"

static bool g_initialized = false;
static bool g_connected = false;
static uhpe_jtag_config_t g_config;

static const uint8_t state_transitions[16][2] = {
    [JTAG_TAP_RESET]      = {JTAG_TAP_RESET, JTAG_TAP_IDLE},
    [JTAG_TAP_IDLE]       = {JTAG_TAP_SELECT_DR, JTAG_TAP_IDLE},
    [JTAG_TAP_SELECT_DR]  = {JTAG_TAP_SELECT_IR, JTAG_TAP_CAPTURE_DR},
    [JTAG_TAP_CAPTURE_DR] = {JTAG_TAP_EXIT1_DR, JTAG_TAP_SHIFT_DR},
    [JTAG_TAP_SHIFT_DR]   = {JTAG_TAP_EXIT1_DR, JTAG_TAP_SHIFT_DR},
    [JTAG_TAP_EXIT1_DR]   = {JTAG_TAP_PAUSE_DR, JTAG_TAP_UPDATE_DR},
    [JTAG_TAP_PAUSE_DR]   = {JTAG_TAP_EXIT2_DR, JTAG_TAP_PAUSE_DR},
    [JTAG_TAP_EXIT2_DR]   = {JTAG_TAP_UPDATE_DR, JTAG_TAP_SHIFT_DR},
    [JTAG_TAP_UPDATE_DR]  = {JTAG_TAP_SELECT_DR, JTAG_TAP_IDLE},
    [JTAG_TAP_SELECT_IR]  = {JTAG_TAP_RESET, JTAG_TAP_CAPTURE_IR},
    [JTAG_TAP_CAPTURE_IR] = {JTAG_TAP_EXIT1_IR, JTAG_TAP_SHIFT_IR},
    [JTAG_TAP_SHIFT_IR]   = {JTAG_TAP_EXIT1_IR, JTAG_TAP_SHIFT_IR},
    [JTAG_TAP_EXIT1_IR]   = {JTAG_TAP_PAUSE_IR, JTAG_TAP_UPDATE_IR},
    [JTAG_TAP_PAUSE_IR]   = {JTAG_TAP_EXIT2_IR, JTAG_TAP_PAUSE_IR},
    [JTAG_TAP_EXIT2_IR]   = {JTAG_TAP_UPDATE_IR, JTAG_TAP_SHIFT_IR},
    [JTAG_TAP_UPDATE_IR]  = {JTAG_TAP_SELECT_DR, JTAG_TAP_IDLE},
};

esp_err_t uhpe_jtag_init(const uhpe_jtag_config_t *config)
{
    if (!config) {
        return ESP_ERR_INVALID_ARG;
    }
    
    memcpy(&g_config, config, sizeof(uhpe_jtag_config_t));
    
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_SET_PIN_MODE,
        .pin_start = 0,
        .pin_count = 4,
        .flags = 0,
        .param1 = config->tck_pin | (config->tms_pin << 8) | 
                  (config->tdi_pin << 16) | (config->tdo_pin << 24),
        .param2 = config->trst_pin | (config->freq_hz << 8),
    };
    
    uhpe_rsp_packet_t rsp;
    esp_err_t ret = uhpe_parallel_bus_command(&cmd, &rsp, 1000);
    
    if (ret == ESP_OK) {
        g_initialized = true;
    }
    
    return ret;
}

esp_err_t uhpe_jtag_deinit(void)
{
    g_initialized = false;
    g_connected = false;
    return ESP_OK;
}

esp_err_t uhpe_jtag_connect(void)
{
    if (!g_initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    
    ESP_ERROR_CHECK(uhpe_jtag_tap_reset());
    
    uint32_t idcodes[JTAG_MAX_DEVICES];
    size_t count = 0;
    esp_err_t ret = uhpe_jtag_read_idcodes(idcodes, &count);
    
    if (ret == ESP_OK && count > 0) {
        g_connected = true;
        g_config.device_count = count;
        
        for (size_t i = 0; i < count && i < JTAG_MAX_DEVICES; i++) {
            g_config.devices[i].idcode = idcodes[i];
            if (idcodes[i] != 0) {
                g_config.devices[i].ir_length = 5;
            }
        }
    }
    
    return ret;
}

esp_err_t uhpe_jtag_disconnect(void)
{
    g_connected = false;
    return uhpe_jtag_tap_reset();
}

bool uhpe_jtag_is_connected(void)
{
    return g_connected;
}

esp_err_t uhpe_jtag_tap_reset(void)
{
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_JTAG_SHIFT,
        .length = 6,
        .param1 = 0x3F,
        .param2 = 0,
    };
    
    uhpe_rsp_packet_t rsp;
    return uhpe_parallel_bus_command(&cmd, &rsp, 1000);
}

esp_err_t uhpe_jtag_goto_state(jtag_tap_state_t state)
{
    uint8_t tms_bits[16];
    size_t bit_count = 0;
    uint8_t current_state = JTAG_TAP_RESET;
    
    while (current_state != state && bit_count < 16) {
        uint8_t tms = (current_state == state) ? 0 : 1;
        tms_bits[bit_count++] = tms;
        current_state = state_transitions[current_state][tms & 1];
    }
    
    if (current_state != state) {
        return ESP_ERR_TIMEOUT;
    }
    
    uint32_t tms_pattern = 0;
    for (size_t i = 0; i < bit_count; i++) {
        tms_pattern |= (tms_bits[i] << i);
    }
    
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_JTAG_SHIFT,
        .length = bit_count,
        .param1 = tms_pattern,
        .param2 = 0,
    };
    
    uhpe_rsp_packet_t rsp;
    return uhpe_parallel_bus_command(&cmd, &rsp, 1000);
}

esp_err_t uhpe_jtag_ir_shift(uint8_t *ir_out, const uint8_t *ir_in, size_t bits)
{
    esp_err_t ret = uhpe_jtag_goto_state(JTAG_TAP_SELECT_IR);
    if (ret != ESP_OK) return ret;
    
    ret = uhpe_jtag_goto_state(JTAG_TAP_SHIFT_IR);
    if (ret != ESP_OK) return ret;
    
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_JTAG_SHIFT,
        .length = bits,
        .param1 = 0,
        .param2 = ir_in ? *(uint32_t*)ir_in : 0,
    };
    
    uhpe_rsp_packet_t rsp;
    ret = uhpe_parallel_bus_command(&cmd, &rsp, 1000);
    
    if (ret == ESP_OK && ir_out && rsp.bytes_rcvd > 0) {
        memcpy(ir_out, &rsp.error_code, (bits + 7) / 8);
    }
    
    uhpe_jtag_goto_state(JTAG_TAP_UPDATE_IR);
    uhpe_jtag_goto_state(JTAG_TAP_IDLE);
    
    return ret;
}

esp_err_t uhpe_jtag_dr_shift(uint8_t *dr_out, const uint8_t *dr_in, size_t bits)
{
    esp_err_t ret = uhpe_jtag_goto_state(JTAG_TAP_SELECT_DR);
    if (ret != ESP_OK) return ret;
    
    ret = uhpe_jtag_goto_state(JTAG_TAP_SHIFT_DR);
    if (ret != ESP_OK) return ret;
    
    uint32_t tdi_value = dr_in ? *(uint32_t*)dr_in : 0;
    
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_JTAG_SHIFT,
        .length = bits,
        .param1 = 0,
        .param2 = tdi_value,
    };
    
    uhpe_rsp_packet_t rsp;
    ret = uhpe_parallel_bus_command(&cmd, &rsp, 1000);
    
    if (ret == ESP_OK && dr_out && rsp.bytes_rcvd > 0) {
        memcpy(dr_out, &rsp.error_code, (bits + 7) / 8);
    }
    
    uhpe_jtag_goto_state(JTAG_TAP_UPDATE_DR);
    uhpe_jtag_goto_state(JTAG_TAP_IDLE);
    
    return ret;
}

esp_err_t uhpe_jtag_scan_chain(uint8_t *idcodes, size_t *count)
{
    return uhpe_jtag_read_idcodes((uint32_t*)idcodes, count);
}

esp_err_t uhpe_jtag_clock(uint32_t tms_pattern, uint32_t tdi_pattern, size_t cycles)
{
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_JTAG_SHIFT,
        .length = cycles,
        .param1 = tms_pattern,
        .param2 = tdi_pattern,
    };
    
    uhpe_rsp_packet_t rsp;
    return uhpe_parallel_bus_command(&cmd, &rsp, 1000);
}

esp_err_t uhpe_jtag_execute(uint32_t address, const uint8_t *data, size_t len)
{
    (void)address;
    (void)data;
    (void)len;
    
    return ESP_OK;
}

esp_err_t uhpe_jtag_read_idcodes(uint32_t *idcodes, size_t *count)
{
    if (!idcodes || !count) {
        return ESP_ERR_INVALID_ARG;
    }
    
    *count = 0;
    
    esp_err_t ret = uhpe_jtag_tap_reset();
    if (ret != ESP_OK) return ret;
    
    ret = uhpe_jtag_goto_state(JTAG_TAP_IDLE);
    if (ret != ESP_OK) return ret;
    
    ret = uhpe_jtag_goto_state(JTAG_TAP_SHIFT_DR);
    if (ret != ESP_OK) return ret;
    
    uint8_t dr_data[4];
    uint32_t idcode = 0;
    
    ret = uhpe_jtag_dr_shift(dr_data, NULL, 32);
    
    if (ret == ESP_OK) {
        memcpy(&idcode, dr_data, 4);
        
        if (idcode != 0xFFFFFFFF && idcode != 0) {
            idcodes[(*count)++] = idcode;
        }
    }
    
    uhpe_jtag_goto_state(JTAG_TAP_IDLE);
    
    return ESP_OK;
}

void uhpe_jtag_operation(uhpe_cmd_packet_t *cmd)
{
    if (!cmd) return;
    
    switch (cmd->cmd) {
        case CMD_JTAG_SHIFT:
            uhpe_jtag_dr_shift(NULL, (const uint8_t*)&cmd->param2, cmd->length);
            break;
            
        default:
            break;
    }
}
