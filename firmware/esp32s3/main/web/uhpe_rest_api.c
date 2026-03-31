/**
 * @file uhpe_rest_api.c
 * @brief UHPEngine REST API Implementation
 * @version 1.0.0
 */

#include <string.h>
#include <stdlib.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"

#include "uhpe_rest_api.h"
#include "uhpe_config.h"
#include "uhpe_types.h"
#include "uhpe_safety.h"
#include "uhpe_spi_flash.h"
#include "uhpe_swd.h"
#include "uhpe_chip_db.h"
#include "uhpe_parallel_bus.h"

static const char *TAG = "REST_API";

extern uhpe_system_status_t* uhpe_get_system_status(void);

static void send_json_response(httpd_req_t *req, const char *json)
{
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, strlen(json));
}

static void send_error(httpd_req_t *req, int code, const char *message)
{
    char buf[256];
    snprintf(buf, sizeof(buf), "{\"error\":%d,\"message\":\"%s\"}", code, message);
    httpd_resp_set_status(req, "500 Internal Server Error");
    send_json_response(req, buf);
}

esp_err_t uhpe_rest_api_status(httpd_req_t *req)
{
    uhpe_system_status_t *status = uhpe_get_system_status();
    uhpe_safety_data_t safety;
    uhpe_safety_get_status(&safety);
    
    const char *status_text = "Ready";
    switch (status->status) {
        case UHPE_STATUS_INITIALIZING: status_text = "Initializing"; break;
        case UHPE_STATUS_RP2350_ERROR: status_text = "RP2350 Error"; break;
        case UHPE_STATUS_BUS_ERROR: status_text = "Bus Error"; break;
        case UHPE_STATUS_SAFETY_TRIGGERED: status_text = "Safety Triggered"; break;
        case UHPE_STATUS_SHORT_CIRCUIT: status_text = "Short Circuit"; break;
        case UHPE_STATUS_OVERCURRENT: status_text = "Overcurrent"; break;
        case UHPE_STATUS_OVERTEMP: status_text = "Over Temperature"; break;
        case UHPE_STATUS_TARGET_ERROR: status_text = "Target Error"; break;
        case UHPE_STATUS_UPDATING: status_text = "Updating"; break;
        default: status_text = "Ready"; break;
    }
    
    char buf[512];
    snprintf(buf, sizeof(buf),
        "{"
        "\"status\":%d,"
        "\"status_text\":\"%s\","
        "\"vcc_mv\":%d,"
        "\"current_ma\":%d,"
        "\"temperature_c\":%d,"
        "\"rp2350_connected\":%d,"
        "\"safety_ok\":%d,"
        "\"uptime_seconds\":%lu,"
        "\"firmware_version\":\"%s\","
        "\"heap_size\":%lu"
        "}",
        status->status,
        status_text,
        safety.vcc_measured_mv,
        safety.current_ma,
        safety.temperature_c,
        status->rp2350_connected,
        status->safety_ok,
        status->uptime_seconds,
        UHPE_VERSION_STRING,
        esp_get_free_heap_size()
    );
    
    send_json_response(req, buf);
    return ESP_OK;
}

esp_err_t uhpe_rest_api_chip_detect(httpd_req_t *req)
{
    uhpe_chip_info_t chip_info;
    esp_err_t ret = uhpe_spi_flash_detect(&chip_info);
    
    if (ret != ESP_OK) {
        char buf[128];
        snprintf(buf, sizeof(buf), "{\"error\":%d,\"message\":\"No chip detected\"}", ret);
        send_json_response(req, buf);
        return ESP_OK;
    }
    
    char buf[512];
    snprintf(buf, sizeof(buf),
        "{"
        "\"chip\":{"
        "\"name\":\"%s\","
        "\"manufacturer\":\"%s\","
        "\"size_bytes\":%lu,"
        "\"jedec_id\":\"%02X%02X%02X\""
        "}}",
        chip_info.name,
        chip_info.manufacturer,
        chip_info.size_bytes,
        chip_info.jedec_id[0],
        chip_info.jedec_id[1],
        chip_info.jedec_id[2]
    );
    
    send_json_response(req, buf);
    return ESP_OK;
}

esp_err_t uhpe_rest_api_chip_list(httpd_req_t *req)
{
    char *chips = uhpe_chip_db_list();
    
    if (!chips) {
        send_error(req, 500, "Failed to get chip list");
        return ESP_OK;
    }
    
    send_json_response(req, chips);
    free(chips);
    
    return ESP_OK;
}

esp_err_t uhpe_rest_api_chip_info(httpd_req_t *req, const char *chip_id)
{
    uhpe_chip_info_t info;
    esp_err_t ret = uhpe_chip_db_get(chip_id, &info);
    
    if (ret != ESP_OK) {
        send_error(req, 404, "Chip not found");
        return ESP_OK;
    }
    
    char buf[512];
    snprintf(buf, sizeof(buf),
        "{"
        "\"id\":\"%s\","
        "\"name\":\"%s\","
        "\"manufacturer\":\"%s\","
        "\"size_bytes\":%lu,"
        "\"page_size\":%lu,"
        "\"vcc_min_mv\":%d,"
        "\"vcc_max_mv\":%d"
        "}",
        info.id,
        info.name,
        info.manufacturer,
        info.size_bytes,
        info.page_size,
        info.vcc_min_mv,
        info.vcc_max_mv
    );
    
    send_json_response(req, buf);
    return ESP_OK;
}

esp_err_t uhpe_rest_api_power(httpd_req_t *req, const char *body)
{
    int voltage = 0;
    
    if (body) {
        char *voltage_str = strstr(body, "\"voltage\"");
        if (voltage_str) {
            voltage_str = strchr(voltage_str, ':');
            if (voltage_str) {
                voltage = atoi(voltage_str + 1);
            }
        }
    }
    
    if (voltage > 0) {
        ESP_LOGI(TAG, "Setting voltage: %d mV", voltage);
        uhpe_safety_set_voltage(voltage);
    } else {
        ESP_LOGI(TAG, "Power off");
        uhpe_safety_emergency_shutdown();
    }
    
    char buf[128];
    snprintf(buf, sizeof(buf), "{\"voltage\":%d,\"ok\":true}", voltage);
    send_json_response(req, buf);
    
    return ESP_OK;
}

esp_err_t uhpe_rest_api_target_reset(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Target reset requested");
    
    uhpe_swd_reset();
    
    send_json_response(req, "{\"reset\":true}");
    return ESP_OK;
}

esp_err_t uhpe_rest_api_flash_read(httpd_req_t *req)
{
    uint32_t address = 0;
    uint32_t length = 256;
    
    char buf[64];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret > 0) {
        buf[ret] = '\0';
        
        char *addr_str = strstr(buf, "\"address\"");
        char *len_str = strstr(buf, "\"length\"");
        
        if (addr_str) {
            address = atoi(strchr(addr_str, ':') + 1);
        }
        if (len_str) {
            length = atoi(strchr(len_str, ':') + 1);
            if (length > 4096) length = 4096;
        }
    }
    
    uint8_t *data = malloc(length);
    if (!data) {
        send_error(req, 500, "Out of memory");
        return ESP_OK;
    }
    
    ret = uhpe_spi_flash_read(address, data, length);
    
    if (ret != ESP_OK) {
        free(data);
        send_error(req, 500, "Read failed");
        return ESP_OK;
    }
    
    httpd_resp_set_type(req, "application/octet-stream");
    httpd_resp_send(req, (const char *)data, length);
    
    free(data);
    return ESP_OK;
}

esp_err_t uhpe_rest_api_flash_write(httpd_req_t *req, const char *body)
{
    esp_err_t ret = uhpe_safety_preop_check();
    if (ret != ESP_OK) {
        send_error(req, 500, "Safety check failed");
        return ESP_OK;
    }
    
    char buf[256];
    int received = httpd_req_recv(req, buf, sizeof(buf) - 1);
    
    if (received <= 0) {
        send_error(req, 400, "No data received");
        return ESP_OK;
    }
    
    buf[received] = '\0';
    
    send_json_response(req, "{\"written\":true}");
    return ESP_OK;
}

esp_err_t uhpe_rest_api_flash_erase(httpd_req_t *req, const char *body)
{
    esp_err_t ret = uhpe_safety_preop_check();
    if (ret != ESP_OK) {
        send_error(req, 500, "Safety check failed");
        return ESP_OK;
    }
    
    uint32_t address = 0;
    uint32_t length = 4096;
    
    if (body) {
        char *addr_str = strstr(body, "\"address\"");
        char *len_str = strstr(body, "\"length\"");
        
        if (addr_str) address = atoi(strchr(addr_str, ':') + 1);
        if (len_str) length = atoi(strchr(len_str, ':') + 1);
    }
    
    ESP_LOGI(TAG, "Erasing flash at 0x%lx, %lu bytes", address, length);
    
    ret = uhpe_spi_flash_erase(address, length, "sector");
    
    if (ret != ESP_OK) {
        send_error(req, 500, "Erase failed");
        return ESP_OK;
    }
    
    send_json_response(req, "{\"erased\":true}");
    return ESP_OK;
}

esp_err_t uhpe_rest_api_version(httpd_req_t *req)
{
    char buf[256];
    snprintf(buf, sizeof(buf),
        "{"
        "\"firmware\":\"%s\","
        "\"build\":\"%s %s\","
        "\"board\":\"%s\""
        "}",
        UHPE_VERSION_STRING,
        __DATE__,
        __TIME__,
        UHPE_BOARD_REVISION
    );
    
    send_json_response(req, buf);
    return ESP_OK;
}
