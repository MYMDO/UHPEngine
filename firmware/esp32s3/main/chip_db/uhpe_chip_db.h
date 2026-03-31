/**
 * @file uhpe_chip_db.h
 * @brief Chip Database Interface
 * @version 1.0.0
 */

#ifndef __UHPE_CHIP_DB_H__
#define __UHPE_CHIP_DB_H__

#include "uhpe_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize chip database
 */
esp_err_t uhpe_chip_db_init(void);

/**
 * @brief Lookup chip by JEDEC ID
 */
esp_err_t uhpe_chip_db_lookup_jedec(const uint8_t jedec_id[3], uhpe_chip_info_t *info);

/**
 * @brief Lookup chip by name
 */
esp_err_t uhpe_chip_db_lookup_name(const char *name, uhpe_chip_info_t *info);

/**
 * @brief Get chip count
 */
size_t uhpe_chip_db_get_count(void);

/**
 * @brief Get chip by index
 */
esp_err_t uhpe_chip_db_get_by_index(size_t index, uhpe_chip_info_t *info);

/**
 * @brief Search chips
 */
esp_err_t uhpe_chip_db_search(const char *query, uhpe_chip_info_t *results[], size_t max_results, size_t *found);

/**
 * @brief Update database from remote
 */
esp_err_t uhpe_chip_db_update(const char *url);

#ifdef __cplusplus
}
#endif

#endif /* __UHPE_CHIP_DB_H__ */
