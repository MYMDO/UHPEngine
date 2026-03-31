/**
 * @file app_main.c
 * @brief UHPEngine ESP32-S3 Main Application Entry Point
 * @version 1.0.0
 * 
 * Universal Hardware Programmer Engine - Main firmware entry point.
 * Handles initialization, task management, and system coordination.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "freertos/FreeRTOS.h"
#include "freertos/FreeRTOSConfig.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/event_groups.h"

#include "esp_system.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "esp_ota_ops.h"
#include "esp_flash.h"
#include "esp_spiffs.h"
#include "esp_wifi.h"
#include "esp_http_server.h"
#include "esp_https_ota.h"

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/spi.h"

#include "uhpe_config.h"
#include "uhpe_types.h"
#include "uhpe_parallel_bus.h"
#include "uhpe_safety.h"
#include "uhpe_spi_flash.h"
#include "uhpe_i2c_eeprom.h"
#include "uhpe_swd.h"
#include "uhpe_chip_db.h"
#include "uhpe_web_server.h"
#include "uhpe_rest_api.h"

static const char *TAG = "UHPE";

/* Global state */
static uhpe_system_status_t g_system_status = {
    .status = UHPE_STATUS_INITIALIZING,
    .rp2350_connected = 0,
};

/* Task handles */
static TaskHandle_t g_safety_task_handle = NULL;
static TaskHandle_t g_comm_task_handle = NULL;
static TaskHandle_t g_web_task_handle = NULL;
static TaskHandle_t g_watchdog_task_handle = NULL;

/* Queues and semaphores */
static QueueHandle_t g_cmd_queue = NULL;
static QueueHandle_t g_event_queue = NULL;
static SemaphoreHandle_t g_bus_mutex = NULL;
static SemaphoreHandle_t g_safety_mutex = NULL;

/* Event bits */
#define WIFI_CONNECTED_BIT    BIT0
#define WIFI_FAIL_BIT         BIT1
#define RP2350_READY_BIT      BIT2
#define OTA_UPDATE_BIT        BIT3

static EventGroupHandle_t g_wifi_event_group = NULL;

/* Forward declarations */
static esp_err_t system_init(void);
static esp_err_t wifi_init(void);
static esp_err_t tasks_init(void);
static esp_err_t chip_db_init(void);

static void safety_task(void *pvParameters);
static void comm_task(void *pvParameters);
static void web_task(void *pvParameters);
static void watchdog_task(void *pvParameters);
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                             int32_t event_id, void *event_data);

static void print_banner(void);

/**
 * @brief Application entry point
 */
void app_main(void)
{
    print_banner();
    
    ESP_LOGI(TAG, "UHPEngine v%s starting...", UHPE_VERSION_STRING);
    ESP_LOGI(TAG, "Chip: %s, Revision %d", CONFIG_IDF_TARGET, esp_chip_info()->model);
    ESP_LOGI(TAG, "CPU frequency: %d MHz", esp_ehطار_enabled() ? 160 : 240);
    ESP_LOGI(TAG, "Free heap: %lu bytes", esp_get_free_heap_size());
    
    /* Initialize system */
    ESP_ERROR_CHECK(system_init());
    
    /* Initialize WiFi */
    ESP_ERROR_CHECK(wifi_init());
    
    /* Initialize chip database */
    ESP_ERROR_CHECK(chip_db_init());
    
    /* Initialize tasks */
    ESP_ERROR_CHECK(tasks_init());
    
    /* Update system status */
    g_system_status.status = UHPE_STATUS_OK;
    
    ESP_LOGI(TAG, "UHPEngine initialized successfully");
    ESP_LOGI(TAG, "Web interface: http://%s:%d", 
              CONFIG_UHPE_WIFI_MODE_AP ? "192.168.4.1" : "auto",
              CONFIG_UHPE_WEB_SERVER_PORT);
    
    /* Main loop - monitoring */
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        
        /* Update uptime */
        g_system_status.uptime_seconds++;
        
        /* Check RP2350 connection */
        if (uhpe_parallel_bus_is_connected()) {
            if (!g_system_status.rp2350_connected) {
                g_system_status.rp2350_connected = 1;
                xEventGroupSetBits(g_wifi_event_group, RP2350_READY_BIT);
                ESP_LOGI(TAG, "RP2350 connected");
            }
        } else {
            if (g_system_status.rp2350_connected) {
                g_system_status.rp2350_connected = 0;
                ESP_LOGW(TAG, "RP2350 disconnected");
            }
        }
    }
}

/**
 * @brief System initialization
 */
static esp_err_t system_init(void)
{
    ESP_LOGI(TAG, "Initializing system...");
    
    /* Initialize NVS */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    /* Create event groups */
    g_wifi_event_group = xEventGroupCreate();
    assert(g_wifi_event_group != NULL);
    
    /* Initialize SPI Flash */
    ret = esp_flash_default_chip_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Default chip init failed: %s", esp_err_to_name(ret));
    }
    
    /* Initialize GPIO */
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << UHPE_LED_STATUS_GPIO) |
                        (1ULL << UHPE_LED_ERROR_GPIO) |
                        (1ULL << UHPE_LED_COMMS_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    
    gpio_set_level(UHPE_LED_STATUS_GPIO, 1);
    gpio_set_level(UHPE_LED_ERROR_GPIO, 0);
    gpio_set_level(UHPE_LED_COMMS_GPIO, 0);
    
    /* Initialize parallel bus */
    ret = uhpe_parallel_bus_init();
    if (ret != UHPE_OK) {
        ESP_LOGE(TAG, "Parallel bus init failed: %d", ret);
        return ESP_FAIL;
    }
    
    /* Initialize safety system */
    ret = uhpe_safety_init();
    if (ret != UHPE_OK) {
        ESP_LOGE(TAG, "Safety system init failed: %d", ret);
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "System initialization complete");
    return ESP_OK;
}

/**
 * @brief WiFi initialization
 */
static esp_err_t wifi_init(void)
{
    ESP_LOGI(TAG, "Initializing WiFi...");
    
    /* Create default event loop */
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    /* Create WiFi station */
    esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
    assert(sta_netif);
    
    /* Create AP */
    esp_netif_t *ap_netif = esp_netif_create_default_wifi_ap();
    assert(ap_netif);
    
    /* WiFi configuration */
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    /* Register event handler */
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, 
                                               &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, 
                                               &wifi_event_handler, NULL));
    
#ifdef CONFIG_UHPE_WIFI_MODE_AP
    /* Start as Access Point */
    wifi_config_t ap_config = {
        .ap = {
            .ssid = CONFIG_UHPE_WIFI_SSID,
            .ssid_len = strlen(CONFIG_UHPE_WIFI_SSID),
            .password = CONFIG_UHPE_WIFI_PASSWORD,
            .max_connection = 4,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK,
            .channel = 6,
        },
    };
    
    if (strlen(CONFIG_UHPE_WIFI_PASSWORD) == 0) {
        ap_config.ap.authmode = WIFI_AUTH_OPEN;
    }
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    ESP_LOGI(TAG, "WiFi AP started: %s", CONFIG_UHPE_WIFI_SSID);
#else
    /* Connect to existing network */
    wifi_config_t sta_config = {
        .sta = {
            .ssid = CONFIG_UHPE_WIFI_SSID,
            .password = CONFIG_UHPE_WIFI_PASSWORD,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "WiFi station starting...");
#endif

    return ESP_OK;
}

/**
 * @brief WiFi event handler
 */
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                              int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_START:
                esp_wifi_connect();
                break;
                
            case WIFI_EVENT_STA_CONNECTED:
                ESP_LOGI(TAG, "WiFi connected to AP");
                g_system_status.wifi_connected = 1;
                break;
                
            case WIFI_EVENT_STA_DISCONNECTED:
                ESP_LOGW(TAG, "WiFi disconnected");
                g_system_status.wifi_connected = 0;
                esp_wifi_connect();
                xEventGroupSetBits(g_wifi_event_group, WIFI_FAIL_BIT);
                break;
                
            case WIFI_EVENT_AP_STACONNECTED:
                ESP_LOGI(TAG, "Station connected to AP");
                gpio_set_level(UHPE_LED_COMMS_GPIO, 1);
                break;
                
            case WIFI_EVENT_AP_STADISCONNECTED:
                ESP_LOGI(TAG, "Station disconnected from AP");
                gpio_set_level(UHPE_LED_COMMS_GPIO, 0);
                break;
        }
    } else if (event_base == IP_EVENT) {
        if (event_id == IP_EVENT_STA_GOT_IP) {
            ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
            ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
            xEventGroupSetBits(g_wifi_event_group, WIFI_CONNECTED_BIT);
        }
    }
}

/**
 * @brief Tasks initialization
 */
static esp_err_t tasks_init(void)
{
    ESP_LOGI(TAG, "Initializing tasks...");
    
    /* Create queues */
    g_cmd_queue = xQueueCreate(UHPE_CMD_QUEUE_SIZE, sizeof(uhpe_cmd_packet_t));
    g_event_queue = xQueueCreate(32, sizeof(uint32_t));
    
    if (!g_cmd_queue || !g_event_queue) {
        ESP_LOGE(TAG, "Failed to create queues");
        return ESP_ERR_NO_MEM;
    }
    
    /* Create semaphores */
    g_bus_mutex = xSemaphoreCreateMutex();
    g_safety_mutex = xSemaphoreCreateMutex();
    
    if (!g_bus_mutex || !g_safety_mutex) {
        ESP_LOGE(TAG, "Failed to create semaphores");
        return ESP_ERR_NO_MEM;
    }
    
    BaseType_t ret;
    
    /* Create safety monitoring task */
    ret = xTaskCreatePinnedToCore(
        safety_task,
        "safety_monitor",
        4096,
        NULL,
        5,
        &g_safety_task_handle,
        0
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create safety task");
        return ESP_ERR_NO_MEM;
    }
    
    /* Create communication task */
    ret = xTaskCreatePinnedToCore(
        comm_task,
        "comm_handler",
        4096,
        NULL,
        4,
        &g_comm_task_handle,
        1
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create comm task");
        return ESP_ERR_NO_MEM;
    }
    
    /* Create web server task */
    ret = xTaskCreatePinnedToCore(
        web_task,
        "web_server",
        8192,
        NULL,
        3,
        &g_web_task_handle,
        1
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create web task");
        return ESP_ERR_NO_MEM;
    }
    
    /* Create watchdog task */
    ret = xTaskCreatePinnedToCore(
        watchdog_task,
        "watchdog",
        2048,
        NULL,
        1,
        &g_watchdog_task_handle,
        0
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create watchdog task");
        return ESP_ERR_NO_MEM;
    }
    
    ESP_LOGI(TAG, "Tasks initialized");
    return ESP_OK;
}

/**
 * @brief Chip database initialization
 */
static esp_err_t chip_db_init(void)
{
    ESP_LOGI(TAG, "Initializing chip database...");
    
    /* Mount SPIFFS */
    esp_vfs_spiffs_conf_t conf = {
        .base_path = "/spiffs",
        .partition_label = "spiffs",
        .max_files = 16,
        .format_if_mount_failed = false,
    };
    
    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "SPIFFS mount failed: %s", esp_err_to_name(ret));
        /* Continue without chip database */
    }
    
    /* Initialize chip database */
    ret = uhpe_chip_db_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Chip DB init failed: %s", esp_err_to_name(ret));
    }
    
    ESP_LOGI(TAG, "Chip database initialized");
    return ESP_OK;
}

/**
 * @brief Safety monitoring task
 */
static void safety_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Safety task started");
    
    uhpe_safety_data_t safety_data = {0};
    TickType_t last_wake_time = xTaskGetTickCount();
    
    uhpe_safety_start();
    
    while (1) {
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(CONFIG_UHPE_SAFETY_CHECK_INTERVAL_MS));
        
        if (xSemaphoreTake(g_safety_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
            if (uhpe_safety_get_status(&safety_data) == UHPE_OK) {
                g_system_status.vcc_mv = safety_data.vcc_measured_mv;
                g_system_status.current_ma = safety_data.current_ma;
                g_system_status.safety_ok = !safety_data.short_detected;
                
                /* Check for faults */
                if (safety_data.short_detected) {
                    ESP_LOGE(TAG, "SHORT CIRCUIT on pin %d!", safety_data.short_pin);
                    g_system_status.status = UHPE_STATUS_SHORT_CIRCUIT;
                    g_system_status.error_count++;
                    gpio_set_level(UHPE_LED_ERROR_GPIO, 1);
                }
                
                if (safety_data.current_ma > CONFIG_UHPE_SAFETY_MAX_CURRENT_MA) {
                    ESP_LOGW(TAG, "Overcurrent: %d mA", safety_data.current_ma);
                    g_system_status.status = UHPE_STATUS_OVERCURRENT;
                }
                
                if (!g_system_status.safety_ok) {
                    uhpe_safety_emergency_shutdown();
                }
            }
            
            xSemaphoreGive(g_safety_mutex);
        }
    }
}

/**
 * @brief Communication handler task
 */
static void comm_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Communication task started");
    
    uhpe_cmd_packet_t cmd;
    
    while (1) {
        if (xQueueReceive(g_cmd_queue, &cmd, portMAX_DELAY) == pdTRUE) {
            gpio_set_level(UHPE_LED_COMMS_GPIO, 1);
            
            /* Process command */
            switch (cmd.cmd) {
                case CMD_NOP:
                    break;
                    
                case CMD_SET_PIN_MODE:
                    ESP_LOGD(TAG, "CMD_SET_PIN_MODE");
                    uhpe_parallel_bus_command(&cmd, NULL, 100);
                    break;
                    
                case CMD_SPI_TRANSFER:
                    ESP_LOGD(TAG, "CMD_SPI_TRANSFER: %lu bytes", cmd.length);
                    uhpe_spi_flash_operation(&cmd);
                    break;
                    
                case CMD_I2C_TRANSFER:
                    ESP_LOGD(TAG, "CMD_I2C_TRANSFER");
                    uhpe_i2c_operation(&cmd);
                    break;
                    
                case CMD_SWD_TRANSFER:
                    ESP_LOGD(TAG, "CMD_SWD_TRANSFER");
                    uhpe_swd_operation(&cmd);
                    break;
                    
                case CMD_GET_STATUS: {
                    uhpe_rsp_packet_t rsp = {
                        .status = g_system_status.status,
                        .flags = g_system_status.rp2350_connected ? RP2350_FLAG_BUSY : 0,
                    };
                    ESP_LOGD(TAG, "CMD_GET_STATUS: %d", rsp.status);
                    break;
                }
                    
                case CMD_RESET:
                    ESP_LOGI(TAG, "Reset command received");
                    vTaskDelay(pdMS_TO_TICKS(100));
                    esp_restart();
                    break;
                    
                default:
                    ESP_LOGW(TAG, "Unknown command: 0x%02X", cmd.cmd);
                    break;
            }
            
            gpio_set_level(UHPE_LED_COMMS_GPIO, 0);
        }
    }
}

/**
 * @brief Web server task
 */
static void web_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Web server task started");
    
    /* Start web server */
    esp_err_t ret = uhpe_web_server_start();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Web server failed: %s", esp_err_to_name(ret));
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "Web server started on port %d", CONFIG_UHPE_WEB_SERVER_PORT);
    
    /* Keep task alive */
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        
        /* Periodic check */
        if (g_system_status.status == UHPE_STATUS_OK) {
            gpio_set_level(UHPE_LED_STATUS_GPIO, 1);
        } else {
            gpio_set_level(UHPE_LED_STATUS_GPIO, 
                          (xTaskGetTickCount() / 500) % 2);
        }
    }
}

/**
 * @brief Watchdog task
 */
static void watchdog_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Watchdog task started");
    
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(60000));  /* 1 minute */
        
        ESP_LOGD(TAG, "Watchdog check - Heap: %lu, Uptime: %lu",
                  esp_get_free_heap_size(), g_system_status.uptime_seconds);
        
        /* Check for hung tasks */
        if (g_system_status.status == UHPE_STATUS_INITIALIZING) {
            if (g_system_status.uptime_seconds > 30) {
                ESP_LOGE(TAG, "Initialization timeout - rebooting");
                esp_restart();
            }
        }
    }
}

/**
 * @brief Print startup banner
 */
static void print_banner(void)
{
    printf("\n");
    printf("╔═══════════════════════════════════════════════════════════════╗\n");
    printf("║                                                               ║\n");
    printf("║   ██╗  ██╗ █████╗ ██████╗ ███████╗                          ║\n");
    printf("║   ██║ ██╔╝██╔══██╗██╔══██╗██╔════╝                          ║\n");
    printf("║   █████╔╝ ███████║██████╔╝███████╗                          ║\n");
    printf("║   ██╔═██╗ ██╔══██║██╔══██╗╚════██║                          ║\n");
    printf("║   ██║  ██╗██║  ██║██║  ██║███████║                          ║\n");
    printf("║   ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝                          ║\n");
    printf("║                                                               ║\n");
    printf("║        Universal Hardware Programmer Engine                    ║\n");
    printf("║        Version %s                                      ║\n", UHPE_VERSION_STRING);
    printf("║                                                               ║\n");
    printf("║        ESP32-S3 (Master) + RP2350 (PIO Engine)            ║\n");
    printf("║                                                               ║\n");
    printf("╚═══════════════════════════════════════════════════════════════╝\n");
    printf("\n");
}

/* Exported functions */
uhpe_system_status_t* uhpe_get_system_status(void)
{
    return &g_system_status;
}

QueueHandle_t uhpe_get_cmd_queue(void)
{
    return g_cmd_queue;
}

SemaphoreHandle_t uhpe_get_bus_mutex(void)
{
    return g_bus_mutex;
}
