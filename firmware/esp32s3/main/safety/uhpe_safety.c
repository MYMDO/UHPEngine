/**
 * @file uhpe_safety.c
 * @brief UHPEngine Safety Monitoring System Implementation
 */

#include "uhpe_safety.h"
#include "uhpe_parallel_bus.h"
#include "driver/adc.h"
#include "driver/i2c.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"

static const char *TAG = "SAFETY";

/* Safety state */
static bool g_safety_initialized = false;
static bool g_safety_running = false;
static bool g_fault_detected = false;
static uint8_t g_fault_pin = 0xFF;
static uhpe_safety_callback_t g_callback = NULL;
static void *g_callback_data = NULL;

/* Current state */
static uhpe_safety_data_t g_safety_data = {0};

/* Monitoring timer */
static TimerHandle_t g_monitor_timer = NULL;

/* I2C addresses */
#define INA219_ADDR             0x40
#define INA219_REG_CONFIG       0x00
#define INA219_REG_SHUNT_V     0x01
#define INA219_REG_BUS_V        0x02
#define INA219_REG_POWER        0x03
#define INA219_REG_CURRENT      0x04
#define INA219_REG_CALIBRATION  0x05

/* INA219 configuration */
#define INA219_CONFIG_BV_MAX_16V   0x01FF
#define INA219_CONFIG_GAIN_1_40MV  0x0000
#define INA219_CONFIG_GAIN_2_80MV  0x0800
#define INA219_CONFIG_GAIN_4_160MV 0x1000
#define INA219_CONFIG_GAIN_8_320MV 0x1800
#define INA219_CONFIG_BUS_RES_12BIT 0x0180
#define INA219_CONFIG_SHUNT_RES_12BIT 0x0003
#define INA219_CONFIG_MODE_SHUNT_BUS_CONTINUOUS 0x0007

/* Calibration for 0.1 Ohm shunt, 1.6A max */
#define INA219_CALIBRATION_VALUE  4096

/* INA219 I2C read */
static esp_err_t ina219_read_reg(uint8_t reg, uint16_t *value)
{
    uint8_t data[2];
    
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (INA219_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (INA219_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(cmd, &data[1], I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    
    esp_err_t ret = i2c_master_cmd_begin(UHPE_I2C_MASTER_NUM, cmd, 100 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    
    if (ret == ESP_OK) {
        *value = (data[0] << 8) | data[1];
    }
    
    return ret;
}

/* INA219 I2C write */
static esp_err_t ina219_write_reg(uint8_t reg, uint16_t value)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (INA219_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, (value >> 8) & 0xFF, true);
    i2c_master_write_byte(cmd, value & 0xFF, true);
    i2c_master_stop(cmd);
    
    esp_err_t ret = i2c_master_cmd_begin(UHPE_I2C_MASTER_NUM, cmd, 100 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    
    return ret;
}

/* Read current from INA219 */
static esp_err_t ina219_read_current(int16_t *current_ma)
{
    uint16_t raw;
    esp_err_t ret = ina219_read_reg(INA219_REG_CURRENT, &raw);
    
    if (ret == ESP_OK) {
        /* Convert to mA: raw * 0.1 / 0.1 = raw */
        /* Actually: raw * calibration / 40960 */
        *current_ma = (int16_t)raw;
    }
    
    return ret;
}

/* Read bus voltage from INA219 */
static esp_err_t ina219_read_voltage(uint16_t *voltage_mv)
{
    uint16_t raw;
    esp_err_t ret = ina219_read_reg(INA219_REG_BUS_V, &raw);
    
    if (ret == ESP_OK) {
        /* Bus voltage: raw * 4mV */
        *voltage_mv = (raw >> 3) * 4;
    }
    
    return ret;
}

/* HC595 shift register write */
static void hc595_write(uint8_t value)
{
    gpio_set_level(UHPE_HC595_LATCH_GPIO, 0);
    
    for (int i = 0; i < 8; i++) {
        gpio_set_level(UHPE_HC595_DATA_GPIO, (value >> i) & 1);
        gpio_set_level(UHPE_HC595_CLK_GPIO, 1);
        esp_rom_delay_us(1);
        gpio_set_level(UHPE_HC595_CLK_GPIO, 0);
    }
    
    gpio_set_level(UHPE_HC595_LATCH_GPIO, 1);
}

uhpe_err_t uhpe_safety_init(void)
{
    if (g_safety_initialized) {
        return UHPE_OK;
    }
    
    ESP_LOGI(TAG, "Initializing safety system...");
    
    /* Configure ADC for voltage measurement */
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(UHPE_VCC_SENSE_GPIO, ADC_ATTEN_DB_11);
    
    /* Configure INA219 */
    uint16_t config = INA219_CONFIG_BV_MAX_16V |
                      INA219_CONFIG_GAIN_1_40MV |
                      INA219_CONFIG_BUS_RES_12BIT |
                      INA219_CONFIG_SHUNT_RES_12BIT |
                      INA219_CONFIG_MODE_SHUNT_BUS_CONTINUOUS;
    
    esp_err_t ret = ina219_write_reg(INA219_REG_CONFIG, config);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "INA219 initialization failed: %s", esp_err_to_name(ret));
    }
    
    ret = ina219_write_reg(INA219_REG_CALIBRATION, INA219_CALIBRATION_VALUE);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "INA219 calibration failed: %s", esp_err_to_name(ret));
    }
    
    /* Configure GPIO for VPP enable */
    gpio_config_t vpp_conf = {
        .pin_bit_mask = (1ULL << UHPE_VPP_ENABLE_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
    };
    gpio_config(&vpp_conf);
    gpio_set_level(UHPE_VPP_ENABLE_GPIO, 0);  /* VPP disabled by default */
    
    /* Configure GPIO for MC34063 switch */
    gpio_config_t mc_conf = {
        .pin_bit_mask = (1ULL << UHPE_MC34063_SWITCH_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
    };
    gpio_config(&mc_conf);
    gpio_set_level(UHPE_MC34063_SWITCH_GPIO, 0);
    
    /* Configure HC595 control pins */
    gpio_config_t hc595_conf = {
        .pin_bit_mask = (1ULL << UHPE_HC595_DATA_GPIO) |
                        (1ULL << UHPE_HC595_CLK_GPIO) |
                        (1ULL << UHPE_HC595_LATCH_GPIO) |
                        (1ULL << UHPE_HC595_OUTPUT_ENABLE_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
    };
    gpio_config(&hc595_conf);
    gpio_set_level(UHPE_HC595_OUTPUT_ENABLE_GPIO, 0);  /* Enable outputs */
    
    g_safety_initialized = true;
    ESP_LOGI(TAG, "Safety system initialized");
    
    return UHPE_OK;
}

uhpe_err_t uhpe_safety_start(void)
{
    if (!g_safety_initialized) {
        return UHPE_ERR_NOT_SUPPORTED;
    }
    
    if (g_safety_running) {
        return UHPE_OK;
    }
    
    ESP_LOGI(TAG, "Starting safety monitoring...");
    
    g_safety_running = true;
    g_fault_detected = false;
    
    return UHPE_OK;
}

void uhpe_safety_stop(void)
{
    g_safety_running = false;
    ESP_LOGI(TAG, "Safety monitoring stopped");
}

uhpe_err_t uhpe_safety_get_status(uhpe_safety_data_t *data)
{
    if (data == NULL) {
        return UHPE_ERR_INVALID_PARAM;
    }
    
    /* Read current */
    int16_t current;
    if (ina219_read_current(&current) == ESP_OK) {
        g_safety_data.current_ma = current;
    }
    
    /* Read voltage */
    uint16_t voltage;
    if (ina219_read_voltage(&voltage) == ESP_OK) {
        g_safety_data.vcc_measured_mv = voltage;
    }
    
    /* Read VPP via ADC if needed */
    int raw = adc1_get_raw(UHPE_VCC_SENSE_GPIO);
    /* Convert ADC to voltage: raw * 3300 / 4095 */
    g_safety_data.vpp_measured_mv = (raw * 3300) / 4095;
    
    g_safety_data.short_detected = g_fault_detected;
    g_safety_data.short_pin = g_fault_pin;
    g_safety_data.last_check_ms = esp_timer_get_time() / 1000;
    
    /* Copy to user buffer */
    *data = g_safety_data;
    
    return UHPE_OK;
}

bool uhpe_safety_is_ok(void)
{
    return !g_fault_detected;
}

void uhpe_safety_emergency_shutdown(void)
{
    ESP_LOGE(TAG, "EMERGENCY SHUTDOWN!");
    
    /* Disable all power outputs */
    gpio_set_level(UHPE_MC34063_SWITCH_GPIO, 0);
    gpio_set_level(UHPE_VPP_ENABLE_GPIO, 0);
    
    /* Set all HC595 outputs to HI-Z */
    hc595_write(0x00);
    
    /* Disable HC595 output enable */
    gpio_set_level(UHPE_HC595_OUTPUT_ENABLE_GPIO, 1);
    
    g_fault_detected = true;
    
    ESP_LOGI(TAG, "All outputs disabled");
}

uhpe_err_t uhpe_safety_preop_check(void)
{
    if (!g_safety_initialized) {
        return UHPE_ERR_NOT_SUPPORTED;
    }
    
    ESP_LOGI(TAG, "Running pre-operation safety check...");
    
    int16_t current;
    
    /* Enable VCC output */
    gpio_set_level(UHPE_MC34063_SWITCH_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    
    /* Read current */
    esp_err_t ret = ina219_read_current(&current);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read current");
        return UHPE_ERR_BUS_ERROR;
    }
    
    /* Check for short circuit */
    if (current > UHPE_SHORT_CIRCUIT_THRESHOLD_MA) {
        ESP_LOGE(TAG, "SHORT CIRCUIT DETECTED! Current: %d mA", current);
        uhpe_safety_emergency_shutdown();
        g_fault_detected = true;
        return UHPE_ERR_SHORT_CIRCUIT;
    }
    
    /* Check voltage */
    uint16_t voltage;
    ret = ina219_read_voltage(&voltage);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read voltage");
    } else {
        if (voltage < UHPE_MIN_VCC_VOLTAGE_MV || 
            voltage > UHPE_MAX_VCC_VOLTAGE_MV) {
            ESP_LOGW(TAG, "Voltage out of range: %d mV", voltage);
        }
    }
    
    /* Test each pin for shorts */
    for (uint8_t pin = 0; pin < UHPE_MAX_PINS; pin++) {
        if (!uhpe_safety_test_pin(pin)) {
            ESP_LOGE(TAG, "Short detected on pin %d", pin);
            g_fault_pin = pin;
            g_fault_detected = true;
            uhpe_safety_emergency_shutdown();
            return UHPE_ERR_SHORT_CIRCUIT;
        }
    }
    
    ESP_LOGI(TAG, "Pre-operation check passed");
    return UHPE_OK;
}

bool uhpe_safety_test_pin(uint8_t pin)
{
    if (pin >= UHPE_MAX_PINS) {
        return false;
    }
    
    int16_t current_before, current_after;
    
    /* Read current before */
    ina219_read_current(&current_before);
    
    /* Set pin to VCC mode via HC595 (simulated) */
    /* In real implementation, this would configure the pin matrix */
    uint8_t test_value = (1 << pin);
    hc595_write(test_value);
    
    vTaskDelay(pdMS_TO_TICKS(1));
    
    /* Read current after */
    ina219_read_current(&current_after);
    
    /* Restore HI-Z */
    hc595_write(0x00);
    
    /* Check for significant current increase */
    int16_t delta = current_after - current_before;
    if (delta > 50) {  /* >50mA increase indicates short */
        return false;
    }
    
    return true;
}

uhpe_err_t uhpe_safety_set_voltage(uint16_t voltage_mv)
{
    if (voltage_mv < UHPE_MIN_VCC_VOLTAGE_MV || 
        voltage_mv > UHPE_MAX_VCC_VOLTAGE_MV) {
        return UHPE_ERR_INVALID_PARAM;
    }
    
    /* Calculate HC595 resistor network value for voltage */
    /* This is a simplified version - actual implementation would use DAC or PWM */
    uint8_t resistor_value = 0;
    
    if (voltage_mv <= 1500) resistor_value = 0;
    else if (voltage_mv <= 1800) resistor_value = 1;
    else if (voltage_mv <= 2500) resistor_value = 2;
    else if (voltage_mv <= 3000) resistor_value = 3;
    else if (voltage_mv <= 3300) resistor_value = 4;
    else if (voltage_mv <= 3600) resistor_value = 5;
    else resistor_value = 6;
    
    /* Send to HC595 */
    hc595_write(resistor_value);
    
    ESP_LOGI(TAG, "Voltage set to %d mV", voltage_mv);
    
    return UHPE_OK;
}

uhpe_err_t uhpe_safety_set_vpp(bool enable)
{
    gpio_set_level(UHPE_VPP_ENABLE_GPIO, enable ? 1 : 0);
    
    ESP_LOGI(TAG, "VPP %s", enable ? "enabled" : "disabled");
    
    return UHPE_OK;
}

uhpe_err_t uhpe_safety_read_current(int16_t *current_ma)
{
    return (ina219_read_current(current_ma) == ESP_OK) ? 
           UHPE_OK : UHPE_ERR_BUS_ERROR;
}

uhpe_err_t uhpe_safety_read_voltage(uint16_t *voltage_mv)
{
    return (ina219_read_voltage(voltage_mv) == ESP_OK) ? 
           UHPE_OK : UHPE_ERR_BUS_ERROR;
}

uhpe_err_t uhpe_safety_register_callback(
    uhpe_safety_callback_t callback,
    void *user_data)
{
    if (callback == NULL) {
        return UHPE_ERR_INVALID_PARAM;
    }
    
    g_callback = callback;
    g_callback_data = user_data;
    
    return UHPE_OK;
}

const char* uhpe_safety_get_last_error(void)
{
    if (g_fault_detected) {
        switch (g_fault_pin) {
            case 0xFF:
                return "Unknown fault";
            default:
                return "Short circuit detected";
        }
    }
    
    return "No error";
}
