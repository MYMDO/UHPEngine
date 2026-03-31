/**
 * @file uhpe_web_server.h
 * @brief UHPEngine Web Server Interface
 * @version 1.0.0
 */

#ifndef __UHPE_WEB_SERVER_H__
#define __UHPE_WEB_SERVER_H__

#include "uhpe_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WEB_SERVER_TASK_PRIORITY    5
#define WEB_SERVER_STACK_SIZE      8192
#define WEB_SERVER_MAX_CONNECTIONS  4

esp_err_t uhpe_web_server_start(void);
esp_err_t uhpe_web_server_stop(void);
bool uhpe_web_server_is_running(void);
esp_err_t uhpe_web_server_register_handlers(void);

#ifdef __cplusplus
}
#endif

#endif /* __UHPE_WEB_SERVER_H__ */
