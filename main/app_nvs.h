/*
 * app_nvs.h
 *
 *  Created on: Nov 25, 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_APP_NVS_H_
#define MAIN_APP_NVS_H_

/**
 * Saves station mode Wifi credentials to NVS
 * @return ESP_OK if successful.
 */
esp_err_t app_nvs_save_sta_creds(void);

/**
 * Loads the previously saved credentials from NVS.
 * @return true if previously saved credentials were found.
 */
bool app_nvs_load_sta_creds(void);

/**
 * Clears station mode credentials from NVS
 * @return ESP_OK if successful.
 */
esp_err_t app_nvs_clear_sta_creds(void);




/**
 * Saves basic authentication info to NVS
 * @return ESP_OK if successful.
 */
esp_err_t app_nvs_save_basic_auth_info(char *user_name, char *user_pass);

/**
 * Loads the previously saved basic authentication info from NVS.
 * @return true if previously saved credentials were found.
 */
bool app_nvs_load_basic_auth_info(char *user_name, char *user_pass);

/**
 * Clears basic authentication info from NVS
 * @return ESP_OK if successful.
 */
esp_err_t app_nvs_clear_basic_auth_info(void);

#endif /* MAIN_APP_NVS_H_ */
