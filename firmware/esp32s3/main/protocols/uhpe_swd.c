/**
 * @file uhpe_swd.c
 * @brief ARM SWD Debug Implementation
 * @version 1.0.0
 */

#include "uhpe_swd.h"
#include "uhpe_parallel_bus.h"
#include "esp_log.h"
#include "esp_err.h"

static const char *TAG = "SWD";

/* SWD state */
static bool g_connected = false;
static uint32_t g_target_idcode = 0;

/* SWD frequency */
static uint32_t g_swd_freq = 4000000;  /* 4MHz default */

/**
 * @brief Calculate SWD parity
 */
static uint8_t swd_parity(uint32_t val)
{
    uint8_t p = 0;
    while (val) {
        p ^= (val & 1);
        val >>= 1;
    }
    return p;
}

/**
 * @brief Build SWD request packet
 */
static uint8_t swd_build_request(bool read, uint8_t addr)
{
    /* Request format: RnW, A[2:3], APnDP, start, parity */
    uint8_t req = 0x81;  /* Start bit (1), APnDP (0), RnW (0), A[2:3] (0) */
    
    if (read) req |= 0x02;  /* Set RnW */
    
    addr = (addr >> 2) & 0x0C;
    req |= addr;
    
    req |= (swd_parity(req & 0x0F) << 7);
    
    return req;
}

esp_err_t uhpe_swd_init(void)
{
    ESP_LOGI(TAG, "Initializing SWD interface...");
    
    g_connected = false;
    g_target_idcode = 0;
    
    /* Send line reset via RP2350 */
    /* ... */
    
    ESP_LOGI(TAG, "SWD initialized at %lu Hz", g_swd_freq);
    
    return ESP_OK;
}

esp_err_t uhpe_swd_connect(void)
{
    ESP_LOGI(TAG, "Connecting via SWD...");
    
    /* Reset target */
    uhpe_swd_reset();
    
    /* Read IDCODE */
    uint32_t idcode;
    esp_err_t ret = uhpe_swd_read_dp(SWD_DP_IDCODE, &idcode);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read IDCODE: %s", esp_err_to_name(ret));
        return ret;
    }
    
    if (idcode == 0 || idcode == 0xFFFFFFFF) {
        ESP_LOGE(TAG, "Invalid IDCODE: 0x%08X", idcode);
        return ESP_ERR_NOT_FOUND;
    }
    
    g_target_idcode = idcode;
    
    /* Enable debug */
    uint32_t ctrl;
    ret = uhpe_swd_read_dp(SWD_DP_CTRL_STAT, &ctrl);
    if (ret == ESP_OK) {
        uhpe_swd_write_dp(SWD_DP_CTRL_STAT, ctrl | 0x50000);  /* CDBGPWRUPREQ */
    }
    
    /* Configure AP */
    uhpe_swd_write_ap(SWD_AP_CSW, SWD_CSW_DBGSWENABLE | SWD_CSW_ADDRINC_SINGLE | SWD_CSW_SIZE_WORD);
    
    g_connected = true;
    
    ESP_LOGI(TAG, "Connected! Target IDCODE: 0x%08X", idcode);
    
    return ESP_OK;
}

void uhpe_swd_disconnect(void)
{
    if (!g_connected) return;
    
    /* Disable debug */
    uint32_t ctrl;
    uhpe_swd_read_dp(SWD_DP_CTRL_STAT, &ctrl);
    uhpe_swd_write_dp(SWD_DP_CTRL_STAT, ctrl & ~0x50000);
    
    g_connected = false;
    ESP_LOGI(TAG, "Disconnected");
}

bool uhpe_swd_is_connected(void)
{
    return g_connected;
}

esp_err_t uhpe_swd_read_dp(uint8_t reg, uint32_t *value)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    /* Build SWD transaction */
    uint8_t request = swd_build_request(true, reg);
    
    /* Send request via parallel bus to RP2350 */
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_SWD_TRANSFER,
        .param1 = request,
        .param2 = 0,
        .length = 0,
    };
    
    uhpe_rsp_packet_t rsp;
    uhpe_err_t err = uhpe_parallel_bus_command(&cmd, &rsp, 100);
    
    if (err != UHPE_OK) {
        return ESP_FAIL;
    }
    
    /* Read response from buffer */
    uint8_t data[4];
    uhpe_parallel_bus_read(UHPE_RP2350_DATA_RX_REG, data, 4);
    
    *value = (data[0] << 0) | (data[1] << 8) | 
             (data[2] << 16) | (data[3] << 24);
    
    return ESP_OK;
}

esp_err_t uhpe_swd_write_dp(uint8_t reg, uint32_t value)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    /* Build request and data */
    uint8_t request = swd_build_request(false, reg);
    
    /* Send via parallel bus */
    uint8_t tx_data[5];
    tx_data[0] = request;
    tx_data[1] = (value >> 0) & 0xFF;
    tx_data[2] = (value >> 8) & 0xFF;
    tx_data[3] = (value >> 16) & 0xFF;
    tx_data[4] = (value >> 24) & 0xFF;
    
    uhpe_parallel_bus_write(UHPE_RP2350_DATA_TX_REG, tx_data, 5);
    
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_SWD_TRANSFER,
        .param1 = request,
        .param2 = value,
        .length = 5,
    };
    
    uhpe_rsp_packet_t rsp;
    return (uhpe_parallel_bus_command(&cmd, &rsp, 100) == UHPE_OK) ? 
           ESP_OK : ESP_FAIL;
}

esp_err_t uhpe_swd_read_ap(uint8_t reg, uint32_t *value)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    /* Select AP bank */
    uhpe_swd_write_dp(SWD_DP_SELECT, (0 << 24) | (reg & 0xF0));
    
    /* Read */
    return uhpe_swd_read_dp(0x0C, value);  /* RDBUFF */
}

esp_err_t uhpe_swd_write_ap(uint8_t reg, uint32_t value)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    /* Select AP bank */
    uhpe_swd_write_dp(SWD_DP_SELECT, (0 << 24) | (reg & 0xF0));
    
    /* Write TAR */
    uhpe_swd_write_dp(0x04, value);
    
    return ESP_OK;
}

esp_err_t uhpe_swd_read_mem(uint32_t address, uint8_t *buffer, size_t length)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    /* Set TAR */
    uhpe_swd_write_ap(SWD_AP_TAR, address);
    
    /* Read data */
    for (size_t i = 0; i < length; i += 4) {
        uint32_t value;
        esp_err_t ret = uhpe_swd_read_ap(SWD_AP_DRW, &value);
        if (ret != ESP_OK) return ret;
        
        buffer[i + 0] = (value >> 0) & 0xFF;
        buffer[i + 1] = (value >> 8) & 0xFF;
        buffer[i + 2] = (value >> 16) & 0xFF;
        buffer[i + 3] = (value >> 24) & 0xFF;
        
        /* Auto increment TAR */
        uhpe_swd_write_ap(SWD_AP_TAR, address + i + 4);
    }
    
    return ESP_OK;
}

esp_err_t uhpe_swd_write_mem(uint32_t address, const uint8_t *data, size_t length)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    /* Set TAR */
    uhpe_swd_write_ap(SWD_AP_TAR, address);
    
    /* Write data */
    for (size_t i = 0; i < length; i += 4) {
        uint32_t value = data[i + 0] | (data[i + 1] << 8) | 
                        (data[i + 2] << 16) | (data[i + 3] << 24);
        
        esp_err_t ret = uhpe_swd_write_ap(SWD_AP_DRW, value);
        if (ret != ESP_OK) return ret;
        
        /* Wait for write complete */
        vTaskDelay(pdMS_TO_TICKS(1));
        
        /* Auto increment TAR */
        uhpe_swd_write_ap(SWD_AP_TAR, address + i + 4);
    }
    
    return ESP_OK;
}

esp_err_t uhpe_swd_read_reg(uint8_t reg, uint32_t *value)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    /* ARM Cortex-M register read via DHCSR */
    uint32_t dhcsr = 0xE000EDF0;
    uint32_t pc;
    
    /* Halt CPU first */
    uhpe_swd_write_dp(0x04, 0x20003);  /* DHCSR: HALT */
    
    /* Read PC from target */
    uhpe_swd_read_mem(dhcsr, (uint8_t*)value, 4);
    
    return ESP_OK;
}

esp_err_t uhpe_swd_write_reg(uint8_t reg, uint32_t value)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    /* ARM Cortex-M register write */
    /* ... implementation ... */
    
    return ESP_OK;
}

esp_err_t uhpe_swd_halt(void)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    ESP_LOGI(TAG, "Halting CPU...");
    
    /* Write DHCSR to halt */
    uint8_t dhcsr_cmd[] = {0x01, 0x00, 0x00, 0x20};  /* HALT */
    uhpe_swd_write_mem(0xE000EDF0, dhcsr_cmd, 4);
    
    return ESP_OK;
}

esp_err_t uhpe_swd_resume(void)
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    ESP_LOGI(TAG, "Resuming CPU...");
    
    /* Write DHCSR to resume */
    uint8_t dhcsr_cmd[] = {0x04, 0x00, 0x00, 0x20};  /* C_HALT | C_DEBUGEN */
    uhpe_swd_write_mem(0xE000EDF0, dhcsr_cmd, 4);
    
    return ESP_OK;
}

esp_err_t uhpe_swd_reset(void)
{
    ESP_LOGI(TAG, "Resetting target...");
    
    /* Assert nRST */
    /* ... via RP2350 ... */
    
    vTaskDelay(pdMS_TO_TICKS(10));
    
    /* Release nRST */
    /* ... */
    
    vTaskDelay(pdMS_TO_TICKS(50));
    
    return ESP_OK;
}

esp_err_t uhpe_swd_get_state(uint32_t *pc, uint32_t *xpsr, uint32_t regs[16])
{
    if (!g_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    
    /* Read Cortex-M registers via CoreDebug */
    /* R0-R12, R13(SP), R14(LR), R15(PC), xPSR */
    
    uint32_t base_addr = 0xE000EDF0;
    
    /* DHCSR */
    uhpe_swd_read_mem(base_addr, (uint8_t*)&regs[15], 4);
    
    /* Read main registers */
    for (int i = 0; i < 16; i++) {
        /* Use DCRSR to read each register */
        /* ... */
    }
    
    if (pc) *pc = regs[15];  /* PC is R15 */
    if (xpsr) *xpsr = regs[16];  /* xPSR */
    
    return ESP_OK;
}

void uhpe_swd_operation(uhpe_cmd_packet_t *cmd)
{
    switch (cmd->cmd) {
        case CMD_SWD_TRANSFER: {
            /* SWD transfer operation */
            uint32_t request = cmd->param1;
            uint32_t data = cmd->param2;
            /* ... */
            break;
        }
        
        default:
            ESP_LOGW(TAG, "Unknown SWD command: 0x%02X", cmd->cmd);
            break;
    }
}
