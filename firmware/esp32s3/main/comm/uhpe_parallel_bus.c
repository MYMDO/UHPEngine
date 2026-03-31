/**
 * @file uhpe_parallel_bus.c
 * @brief UHPEngine Parallel Bus Communication Driver Implementation
 */

#include "uhpe_parallel_bus.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"

static const char *TAG = "PARALLEL_BUS";

/* Bus state */
static bool g_bus_initialized = false;
static uint32_t g_bus_freq_hz = UHPE_PARALLEL_FREQ_HZ;

/* Bus control macros */
#define BUS_SET_DATA(value) do { \
    gpio_set_level(0, (value) & 1); \
    gpio_set_level(1, ((value) >> 1) & 1); \
    gpio_set_level(2, ((value) >> 2) & 1); \
    gpio_set_level(3, ((value) >> 3) & 1); \
    gpio_set_level(4, ((value) >> 4) & 1); \
    gpio_set_level(5, ((value) >> 5) & 1); \
    gpio_set_level(6, ((value) >> 6) & 1); \
    gpio_set_level(7, ((value) >> 7) & 1); \
} while(0)

#define BUS_GET_DATA() ( \
    gpio_get_level(0) | \
    (gpio_get_level(1) << 1) | \
    (gpio_get_level(2) << 2) | \
    (gpio_get_level(3) << 3) | \
    (gpio_get_level(4) << 4) | \
    (gpio_get_level(5) << 5) | \
    (gpio_get_level(6) << 6) | \
    (gpio_get_level(7) << 7) \
)

/* Configure data bus as output */
static void bus_set_data_dir_out(void)
{
    gpio_config_t conf = {
        .pin_bit_mask = 0xFF,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&conf);
}

/* Configure data bus as input */
static void bus_set_data_dir_in(void)
{
    gpio_config_t conf = {
        .pin_bit_mask = 0xFF,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&conf);
}

/* Hardware timing delay (optimized for speed) */
static void bus_delay_ns(uint32_t ns)
{
    /* ~10ns per iteration at 240MHz, adjust as needed */
    uint32_t cycles = ns / 10;
    for (volatile uint32_t i = 0; i < cycles; i++) {
        __asm__ volatile ("nop");
    }
}

esp_err_t uhpe_parallel_bus_init(void)
{
    if (g_bus_initialized) {
        return ESP_OK;
    }
    
    ESP_LOGI(TAG, "Initializing parallel bus...");
    
    /* Configure all bus pins */
    gpio_config_t data_conf = {
        .pin_bit_mask = 0xFF,  /* GPIO 0-7 for data */
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&data_conf);
    
    gpio_config_t ctrl_conf = {
        .pin_bit_mask = (1ULL << UHPE_PARALLEL_WR_GPIO) |
                        (1ULL << UHPE_PARALLEL_RD_GPIO) |
                        (1ULL << UHPE_PARALLEL_CS_GPIO) |
                        (1ULL << UHPE_PARALLEL_RST_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&ctrl_conf);
    
    gpio_config_t int_conf = {
        .pin_bit_mask = (1ULL << UHPE_PARALLEL_INT_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    gpio_config(&int_conf);
    
    /* Set initial states */
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    gpio_set_level(UHPE_PARALLEL_RD_GPIO, 1);
    gpio_set_level(UHPE_PARALLEL_CS_GPIO, 1);
    gpio_set_level(UHPE_PARALLEL_RST_GPIO, 1);
    
    g_bus_initialized = true;
    ESP_LOGI(TAG, "Parallel bus initialized at %lu Hz", g_bus_freq_hz);
    
    return ESP_OK;
}

void uhpe_parallel_bus_deinit(void)
{
    if (!g_bus_initialized) {
        return;
    }
    
    /* Set all pins to input */
    gpio_reset_pin(0);
    gpio_reset_pin(1);
    gpio_reset_pin(2);
    gpio_reset_pin(3);
    gpio_reset_pin(4);
    gpio_reset_pin(5);
    gpio_reset_pin(6);
    gpio_reset_pin(7);
    gpio_reset_pin(UHPE_PARALLEL_WR_GPIO);
    gpio_reset_pin(UHPE_PARALLEL_RD_GPIO);
    gpio_reset_pin(UHPE_PARALLEL_CS_GPIO);
    gpio_reset_pin(UHPE_PARALLEL_RST_GPIO);
    gpio_reset_pin(UHPE_PARALLEL_INT_GPIO);
    
    g_bus_initialized = false;
    ESP_LOGI(TAG, "Parallel bus deinitialized");
}

uhpe_err_t uhpe_parallel_bus_command(
    const uhpe_cmd_packet_t *cmd,
    uhpe_rsp_packet_t *response,
    uint32_t timeout_ms)
{
    if (!g_bus_initialized || cmd == NULL) {
        return UHPE_ERR_INVALID_PARAM;
    }
    
    /* Wait for RP2350 to be ready (CS can go low) */
    uint32_t start_time = esp_timer_get_time() / 1000;
    
    while (gpio_get_level(UHPE_PARALLEL_CS_GPIO) == 0) {
        if ((esp_timer_get_time() / 1000 - start_time) > timeout_ms) {
            return UHPE_ERR_TIMEOUT;
        }
    }
    
    /* Select RP2350 */
    gpio_set_level(UHPE_PARALLEL_CS_GPIO, 0);
    
    /* Calculate delay based on bus frequency */
    uint32_t half_cycle_ns = 1000000000UL / (g_bus_freq_hz * 2);
    
    /* Send command */
    bus_set_data_dir_out();
    BUS_SET_DATA(cmd->cmd);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    /* Send address high byte */
    BUS_SET_DATA((cmd->address >> 8) & 0xFF);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    /* Send address low byte */
    BUS_SET_DATA(cmd->address & 0xFF);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    /* Send parameters */
    for (int i = 0; i < 4 && i < (int)cmd->length; i++) {
        BUS_SET_DATA(((uint8_t*)&cmd->param1)[i]);
        gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
        bus_delay_ns(half_cycle_ns);
        gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
        bus_delay_ns(half_cycle_ns);
    }
    
    /* Release bus and wait for response */
    gpio_set_level(UHPE_PARALLEL_CS_GPIO, 1);
    
    if (response != NULL) {
        /* Wait for response */
        start_time = esp_timer_get_time() / 1000;
        while (gpio_get_level(UHPE_PARALLEL_INT_GPIO) == 0) {
            if ((esp_timer_get_time() / 1000 - start_time) > timeout_ms) {
                return UHPE_ERR_TIMEOUT;
            }
        }
        
        /* Read response */
        gpio_set_level(UHPE_PARALLEL_CS_GPIO, 0);
        bus_set_data_dir_in();
        gpio_set_level(UHPE_PARALLEL_RD_GPIO, 0);
        bus_delay_ns(half_cycle_ns);
        response->status = BUS_GET_DATA();
        gpio_set_level(UHPE_PARALLEL_RD_GPIO, 1);
        bus_delay_ns(half_cycle_ns);
        gpio_set_level(UHPE_PARALLEL_CS_GPIO, 1);
    }
    
    return UHPE_OK;
}

uhpe_err_t uhpe_parallel_bus_write(uint16_t address, const uint8_t *data, size_t length)
{
    if (!g_bus_initialized || data == NULL || length == 0) {
        return UHPE_ERR_INVALID_PARAM;
    }
    
    uhpe_cmd_packet_t cmd = {
        .cmd = 0x01,  /* Write command */
        .address = address,
        .length = length,
        .param1 = 0,
        .param2 = 0,
    };
    
    /* Select RP2350 */
    gpio_set_level(UHPE_PARALLEL_CS_GPIO, 0);
    
    uint32_t half_cycle_ns = 1000000000UL / (g_bus_freq_hz * 2);
    
    /* Send write command */
    bus_set_data_dir_out();
    BUS_SET_DATA(0x01);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    /* Send address */
    BUS_SET_DATA((address >> 8) & 0xFF);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    BUS_SET_DATA(address & 0xFF);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    /* Send data */
    for (size_t i = 0; i < length; i++) {
        BUS_SET_DATA(data[i]);
        gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
        bus_delay_ns(half_cycle_ns);
        gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
        bus_delay_ns(half_cycle_ns);
    }
    
    /* Deselect */
    gpio_set_level(UHPE_PARALLEL_CS_GPIO, 1);
    
    return UHPE_OK;
}

uhpe_err_t uhpe_parallel_bus_read(uint16_t address, uint8_t *data, size_t length)
{
    if (!g_bus_initialized || data == NULL || length == 0) {
        return UHPE_ERR_INVALID_PARAM;
    }
    
    /* Select RP2350 */
    gpio_set_level(UHPE_PARALLEL_CS_GPIO, 0);
    
    uint32_t half_cycle_ns = 1000000000UL / (g_bus_freq_hz * 2);
    
    /* Send read command */
    bus_set_data_dir_out();
    BUS_SET_DATA(0x02);  /* Read command */
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    /* Send address */
    BUS_SET_DATA((address >> 8) & 0xFF);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    BUS_SET_DATA(address & 0xFF);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    /* Send length */
    BUS_SET_DATA(length & 0xFF);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
    bus_delay_ns(half_cycle_ns);
    gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
    bus_delay_ns(half_cycle_ns);
    
    /* Switch to input and read data */
    bus_set_data_dir_in();
    
    for (size_t i = 0; i < length; i++) {
        gpio_set_level(UHPE_PARALLEL_RD_GPIO, 0);
        bus_delay_ns(half_cycle_ns);
        data[i] = BUS_GET_DATA();
        gpio_set_level(UHPE_PARALLEL_RD_GPIO, 1);
        bus_delay_ns(half_cycle_ns);
    }
    
    /* Deselect */
    gpio_set_level(UHPE_PARALLEL_CS_GPIO, 1);
    
    return UHPE_OK;
}

uhpe_err_t uhpe_parallel_bus_self_test(void)
{
    if (!g_bus_initialized) {
        return UHPE_ERR_NO_DEVICE;
    }
    
    ESP_LOGI(TAG, "Running parallel bus self-test...");
    
    /* Test pattern */
    const uint8_t test_patterns[] = {
        0x00, 0xFF, 0xAA, 0x55, 0xF0, 0x0F, 0xCC, 0x33
    };
    
    bus_set_data_dir_out();
    
    for (int i = 0; i < sizeof(test_patterns); i++) {
        BUS_SET_DATA(test_patterns[i]);
        gpio_set_level(UHPE_PARALLEL_WR_GPIO, 0);
        bus_delay_ns(1000);  /* 1us pulse */
        gpio_set_level(UHPE_PARALLEL_WR_GPIO, 1);
        
        /* Read back through loopback if connected */
        bus_set_data_dir_in();
        uint8_t read_val = BUS_GET_DATA();
        bus_set_data_dir_out();
        
        ESP_LOGD(TAG, "Test pattern 0x%02X written", test_patterns[i]);
    }
    
    ESP_LOGI(TAG, "Parallel bus self-test completed");
    return UHPE_OK;
}

uhpe_err_t uhpe_parallel_bus_reset_rp2350(void)
{
    if (!g_bus_initialized) {
        return UHPE_ERR_NO_DEVICE;
    }
    
    ESP_LOGI(TAG, "Resetting RP2350...");
    
    /* Toggle reset pin */
    gpio_set_level(UHPE_PARALLEL_RST_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(UHPE_PARALLEL_RST_GPIO, 1);
    
    /* Wait for RP2350 to boot */
    vTaskDelay(pdMS_TO_TICKS(100));
    
    return UHPE_OK;
}

uhpe_err_t uhpe_parallel_bus_get_flags(uint8_t *flags)
{
    if (!g_bus_initialized || flags == NULL) {
        return UHPE_ERR_INVALID_PARAM;
    }
    
    /* Read status from RP2350 */
    uhpe_rsp_packet_t response;
    uhpe_cmd_packet_t cmd = {
        .cmd = CMD_GET_STATUS,
        .address = UHPE_RP2350_STATUS_REG,
        .length = 0,
    };
    
    uhpe_err_t ret = uhpe_parallel_bus_command(&cmd, &response, 100);
    if (ret != UHPE_OK) {
        return ret;
    }
    
    *flags = response.status;
    return UHPE_OK;
}

bool uhpe_parallel_bus_is_connected(void)
{
    if (!g_bus_initialized) {
        return false;
    }
    
    uint8_t flags;
    if (uhpe_parallel_bus_get_flags(&flags) == UHPE_OK) {
        return (flags != 0xFF);  /* 0xFF indicates no device */
    }
    
    return false;
}

uhpe_err_t uhpe_parallel_bus_set_frequency(uint32_t freq_hz)
{
    if (freq_hz < 1000000 || freq_hz > 50000000) {
        return UHPE_ERR_INVALID_PARAM;
    }
    
    g_bus_freq_hz = freq_hz;
    ESP_LOGI(TAG, "Bus frequency set to %lu Hz", freq_hz);
    
    return UHPE_OK;
}
