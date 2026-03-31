/**
 * @file uhpe_swd.h
 * @brief ARM SWD Debug Interface
 * @version 1.0.0
 */

#ifndef __UHPE_SWD_H__
#define __UHPE_SWD_H__

#include "uhpe_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* SWD DP Registers */
#define SWD_DP_IDCODE      0x00
#define SWD_DP_ABORT       0x00
#define SWD_DP_CTRL_STAT    0x04
#define SWD_DP_WCR         0x08
#define SWD_DP_RESEND      0x08
#define SWD_DP_SELECT      0x08
#define SWD_DP_RDBUFF      0x0C

/* SWD AP Registers */
#define SWD_AP_CSW         0x00
#define SWD_AP_TAR         0x04
#define SWD_AP_DRW         0x0C
#define SWD_AP_DB0         0x10
#define SWD_AP_CFG         0x04
#define SWD_AP_BASE        0x08
#define SWD_AP_EXT         0x08

/* CSW values */
#define SWD_CSW_DBGSWENABLE    (1 << 31)
#define SWD_CSW_SPIDEN          (1 << 30)
#define SWD_CSW_SPROTECT        (1 << 23)
#define SWD_CSW_DBGEN           (1 << 22)
#define SWD_CSW_MASTERTYPE      (1 << 20)
#define SWD_CSW_TRINPROG        (1 << 19)
#define SWD_CSW_TRINMODE        (1 << 18)
#define SWD_CSW_DEVICEEN        (1 << 16)
#define SWD_CSW_ADDRINC_NONE    (0 << 4)
#define SWD_CSW_ADDRINC_SINGLE  (1 << 4)
#define SWD_CSW_ADDRINC_PACKED  (2 << 4)
#define SWD_CSW_SIZE_BYTE       (0 << 0)
#define SWD_CSW_SIZE_HALFWORD   (1 << 0)
#define SWD_CSW_SIZE_WORD       (2 << 0)

/* CTRL_STAT values */
#define SWD_CTRL_STICKYERR      (1 << 5)
#define SWD_CTRL_STICKYCMP      (1 << 4)
#define SWD_CTRL_TRNMODE        (1 << 3)
#define SWD_CTRL_STICKYORUN     (1 << 2)
#define SWD_CTRL_WDATAERR       (1 << 1)
#define SWD_CTRL_ORUNDETECT     (1 << 0)

/* ABORT values */
#define SWD_ABORT_DAPABORT      (1 << 0)
#define SWD_ABORT_STKCMPCLR     (1 << 1)
#define SWD_ABORT_STKERRCLR     (1 << 2)
#define SWD_ABORT_WDERRCLR      (1 << 3)
#define SWD_ABORT_ORUNERRCLR     (1 << 4)

/**
 * @brief Initialize SWD interface
 */
esp_err_t uhpe_swd_init(void);

/**
 * @brief Connect to target via SWD
 * @return Error code
 */
esp_err_t uhpe_swd_connect(void);

/**
 * @brief Disconnect from target
 */
void uhpe_swd_disconnect(void);

/**
 * @brief Check if connected
 * @return true if connected
 */
bool uhpe_swd_is_connected(void);

/**
 * @brief Read DP register
 */
esp_err_t uhpe_swd_read_dp(uint8_t reg, uint32_t *value);

/**
 * @brief Write DP register
 */
esp_err_t uhpe_swd_write_dp(uint8_t reg, uint32_t value);

/**
 * @brief Read AP register
 */
esp_err_t uhpe_swd_read_ap(uint8_t reg, uint32_t *value);

/**
 * @brief Write AP register
 */
esp_err_t uhpe_swd_write_ap(uint8_t reg, uint32_t value);

/**
 * @brief Read memory via AP
 */
esp_err_t uhpe_swd_read_mem(uint32_t address, uint8_t *buffer, size_t length);

/**
 * @brief Write memory via AP
 */
esp_err_t uhpe_swd_write_mem(uint32_t address, const uint8_t *data, size_t length);

/**
 * @brief Read CPU register
 */
esp_err_t uhpe_swd_read_reg(uint8_t reg, uint32_t *value);

/**
 * @brief Write CPU register
 */
esp_err_t uhpe_swd_write_reg(uint8_t reg, uint32_t value);

/**
 * @brief Halt CPU
 */
esp_err_t uhpe_swd_halt(void);

/**
 * @brief Resume CPU
 */
esp_err_t uhpe_swd_resume(void);

/**
 * @brief Reset target
 */
esp_err_t uhpe_swd_reset(void);

/**
 * @brief Get CPU state
 */
esp_err_t uhpe_swd_get_state(uint32_t *pc, uint32_t *xpsr, uint32_t regs[16]);

/**
 * @brief SWD command handler
 */
void uhpe_swd_operation(uhpe_cmd_packet_t *cmd);

#ifdef __cplusplus
}
#endif

#endif /* __UHPE_SWD_H__ */
