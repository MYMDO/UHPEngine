/**
 * @file uhpe_rest_api.h
 * @brief UHPEngine REST API Handlers
 * @version 1.0.0
 */

#ifndef __UHPE_REST_API_H__
#define __UHPE_REST_API_H__

#include "uhpe_types.h"
#include <esp_http_server.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t uhpe_rest_api_status(httpd_req_t *req);
esp_err_t uhpe_rest_api_chip_detect(httpd_req_t *req);
esp_err_t uhpe_rest_api_chip_list(httpd_req_t *req);
esp_err_t uhpe_rest_api_chip_info(httpd_req_t *req, const char *chip_id);
esp_err_t uhpe_rest_api_power(httpd_req_t *req, const char *body);
esp_err_t uhpe_rest_api_target_reset(httpd_req_t *req);
esp_err_t uhpe_rest_api_flash_read(httpd_req_t *req);
esp_err_t uhpe_rest_api_flash_write(httpd_req_t *req, const char *body);
esp_err_t uhpe_rest_api_flash_erase(httpd_req_t *req, const char *body);
esp_err_t uhpe_rest_api_version(httpd_req_t *req);

#ifdef __cplusplus
}
#endif

#endif /* __UHPE_REST_API_H__ */
