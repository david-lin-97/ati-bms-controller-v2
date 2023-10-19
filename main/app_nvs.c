/*
 * app_nvs.c
 *
 *  Created on: Nov 25, 2022
 *      Author: Marc.Lozarita
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <Wifi.h>

#include "esp_log.h"
#include "nvs_flash.h"

#include "app_nvs.h"

// Tag for logging to the monitor
static const char TAG[] = "wifi_nvs";

// NVS name space used for station mode credentials
const char app_nvs_sta_creds_namespace[] = "stacreds";
const char app_nvs_basic_auth_namespace[] = "authinfo";

esp_err_t app_nvs_save_sta_creds(void)
{
	nvs_handle handle;
	esp_err_t esp_err;
	ESP_LOGI(TAG, "app_nvs_save_sta_creds: Saving station mode credentials to flash");

	wifi_config_t *wifi_sta_config = wifi_app_get_wifi_config();
	wifi_static_ip_settings_t *wifi_sta_static_ip = wifi_app_get_wifi_static_ip();

//    ESP_LOGW(TAG, "app_nvs_save_sta_creds: check wifi_static_ip, static ip: %s netmask: %s gateway: %s", wifi_sta_static_ip->m_staticIp, wifi_sta_static_ip->m_staticNetMask, wifi_sta_static_ip->m_staticGateway);

	if (wifi_sta_config)
	{
		esp_err = nvs_open(app_nvs_sta_creds_namespace, NVS_READWRITE, &handle);
		if (esp_err != ESP_OK)
		{
			printf("app_nvs_save_sta_creds: Error (%s) opening NVS handle!\n", esp_err_to_name(esp_err));
			return esp_err;
		}

		// Set SSID
		esp_err = nvs_set_blob(handle, "ssid", wifi_sta_config->sta.ssid, MAX_SSID_LENGTH);
		if (esp_err != ESP_OK)
		{
			printf("app_nvs_save_sta_creds: Error (%s) setting SSID to NVS!\n", esp_err_to_name(esp_err));
			return esp_err;
		}

		// Set Password
		esp_err = nvs_set_blob(handle, "password", wifi_sta_config->sta.password, MAX_PASSWORD_LENGTH);
		if (esp_err != ESP_OK)
		{
			printf("app_nvs_save_sta_creds: Error (%s) setting Password to NVS!\n", esp_err_to_name(esp_err));
			return esp_err;
		}

		if (GetStaticIpFlag())
		{
            // Set static ip address
            esp_err = nvs_set_blob(handle, "staticip", wifi_sta_static_ip->m_staticIp, sizeof(wifi_sta_static_ip->m_staticIp));
            if (esp_err != ESP_OK)
            {
                printf("app_nvs_save_sta_creds: Error (%s) setting static ip to NVS!\n", esp_err_to_name(esp_err));
                return esp_err;
            }

            // Set static netmask
            esp_err = nvs_set_blob(handle, "staticNetMask", wifi_sta_static_ip->m_staticNetMask, sizeof(wifi_sta_static_ip->m_staticNetMask));
            if (esp_err != ESP_OK)
            {
                printf("app_nvs_save_sta_creds: Error (%s) setting static netmask to NVS!\n", esp_err_to_name(esp_err));
                return esp_err;
            }

            // Set static gateway
            esp_err = nvs_set_blob(handle, "staticgw", wifi_sta_static_ip->m_staticGateway, sizeof(wifi_sta_static_ip->m_staticGateway));
            if (esp_err != ESP_OK)
            {
                printf("app_nvs_save_sta_creds: Error (%s) setting static gateway to NVS!\n", esp_err_to_name(esp_err));
                return esp_err;
            }
		}

		// Commit credentials to NVS
		esp_err = nvs_commit(handle);
		if (esp_err != ESP_OK)
		{
			printf("app_nvs_save_sta_creds: Error (%s) comitting credentials to NVS!\n", esp_err_to_name(esp_err));
			return esp_err;
		}
		nvs_close(handle);
		ESP_LOGW(TAG, "app_nvs_save_sta_creds: wrote wifi_sta_config: Station SSID: %s Password: %s", wifi_sta_config->sta.ssid, wifi_sta_config->sta.password);
		ESP_LOGW(TAG, "app_nvs_save_sta_creds: wrote wifi_static_ip, static ip: %s netmask: %s gateway: %s", wifi_sta_static_ip->m_staticIp, wifi_sta_static_ip->m_staticNetMask, wifi_sta_static_ip->m_staticGateway);
	}

	printf("app_nvs_save_sta_creds: returned ESP_OK\n");
	return ESP_OK;
}

bool app_nvs_load_sta_creds(void)
{
	nvs_handle handle;
	esp_err_t esp_err;

	ESP_LOGI(TAG, "app_nvs_load_sta_creds: Loading Wifi credentials from flash");

	if (nvs_open(app_nvs_sta_creds_namespace, NVS_READONLY, &handle) == ESP_OK)
	{
		wifi_config_t *wifi_sta_config = wifi_app_get_wifi_config();

		if (wifi_sta_config == NULL)
		{
			wifi_sta_config = (wifi_config_t*)malloc(sizeof(wifi_config_t));
		}
		memset(wifi_sta_config, 0x00, sizeof(wifi_config_t));

		// Allocate buffer
		size_t wifi_config_size = sizeof(wifi_config_t);
		uint8_t *wifi_config_buff = (uint8_t*)malloc(sizeof(uint8_t) * wifi_config_size);
		memset(wifi_config_buff, 0x00, sizeof(wifi_config_size));

		// Load SSID
		wifi_config_size = sizeof(wifi_sta_config->sta.ssid);
		esp_err = nvs_get_blob(handle, "ssid", wifi_config_buff, &wifi_config_size);
		if (esp_err != ESP_OK)
		{
			free(wifi_config_buff);
			printf("app_nvs_load_sta_creds: (%s) no station SSID found in NVS\n", esp_err_to_name(esp_err));
			return false;
		}
		memcpy(wifi_sta_config->sta.ssid, wifi_config_buff, wifi_config_size);

		// Load Password
		wifi_config_size = sizeof(wifi_sta_config->sta.password);
		esp_err = nvs_get_blob(handle, "password", wifi_config_buff, &wifi_config_size);
		if (esp_err != ESP_OK)
		{
			free(wifi_config_buff);
			printf("app_nvs_load_sta_creds: (%s) retrieving password!\n", esp_err_to_name(esp_err));
			return false;
		}
		memcpy(wifi_sta_config->sta.password, wifi_config_buff, wifi_config_size);

		if (GetStaticIpFlag())
		{
            // Initialize static ip settings
            wifi_static_ip_settings_t *wifi_sta_static_ip = wifi_app_get_wifi_static_ip();

            if (wifi_sta_static_ip == NULL)
            {
                wifi_sta_static_ip = (wifi_static_ip_settings_t*)malloc(sizeof(wifi_static_ip_settings_t));
            }
            memset(wifi_sta_static_ip, 0x00, sizeof(wifi_static_ip_settings_t));

            // Allocate buffer
            size_t wifi_staticip_size = sizeof(wifi_static_ip_settings_t);
            uint8_t *wifi_staticip_buff = (uint8_t*)malloc(sizeof(uint8_t) * wifi_staticip_size);
            memset(wifi_staticip_buff, 0x00, sizeof(wifi_staticip_size));

            // Load static ip address
            wifi_staticip_size = sizeof(wifi_sta_static_ip->m_staticIp);
            esp_err = nvs_get_blob(handle, "staticip", wifi_staticip_buff, &wifi_staticip_size);
            if (esp_err != ESP_OK)
            {
                free(wifi_staticip_buff);
                printf("app_nvs_load_sta_creds: (%s) no staic ip address found in NVS\n", esp_err_to_name(esp_err));
                return false;
            }

            memcpy(wifi_sta_static_ip->m_staticIp, wifi_staticip_buff, wifi_staticip_size);
            SetStaticIpFlag(true);

            // Load static netmask address
            wifi_staticip_size = sizeof(wifi_sta_static_ip->m_staticNetMask);
            esp_err = nvs_get_blob(handle, "staticNetMask", wifi_staticip_buff, &wifi_staticip_size);
            if (esp_err != ESP_OK)
            {
                free(wifi_staticip_buff);
                printf("app_nvs_load_sta_creds: (%s) no staic netmask address found in NVS\n", esp_err_to_name(esp_err));
                return false;
            }

            memcpy(wifi_sta_static_ip->m_staticNetMask, wifi_staticip_buff, wifi_staticip_size);

            // Load static gateway address
            wifi_staticip_size = sizeof(wifi_sta_static_ip->m_staticGateway);
            esp_err = nvs_get_blob(handle, "staticgw", wifi_staticip_buff, &wifi_staticip_size);
            if (esp_err != ESP_OK)
            {
                free(wifi_staticip_buff);
                printf("app_nvs_load_sta_creds: (%s) no staic gateway address found in NVS\n", esp_err_to_name(esp_err));
                return false;
            }

            memcpy(wifi_sta_static_ip->m_staticGateway, wifi_staticip_buff, wifi_staticip_size);

            free(wifi_staticip_buff);
            printf("app_nvs_load_sta_creds: static: %s netmask: %s gateway: %s\n", wifi_sta_static_ip->m_staticIp, wifi_sta_static_ip->m_staticNetMask, wifi_sta_static_ip->m_staticGateway);
		}

		free(wifi_config_buff);
		nvs_close(handle);

		printf("app_nvs_load_sta_creds: SSID: %s Password: %s\n", wifi_sta_config->sta.ssid, wifi_sta_config->sta.password);

		return wifi_sta_config->sta.ssid[0] != '\0';
	}
	else
	{
		return false;
	}
}

esp_err_t app_nvs_clear_sta_creds(void)
{
	nvs_handle handle;
	esp_err_t esp_err;
	ESP_LOGI(TAG, "app_nvs_clear_sta_creds: Clearing Wifi station mode credentials from flash");

	esp_err = nvs_open(app_nvs_sta_creds_namespace, NVS_READWRITE, &handle);
	if (esp_err != ESP_OK)
	{
		printf("app_nvs_clear_sta_creds: Error (%s) opening NVS handle!\n", esp_err_to_name(esp_err));
		return esp_err;
	}

	// Erase credentials
	esp_err = nvs_erase_all(handle);
	if (esp_err != ESP_OK)
	{
		printf("app_nvs_clear_sta_creds: Error (%s) erasing station mode credentials!\n", esp_err_to_name(esp_err));
		return esp_err;
	}

	// Commit clearing credentials from NVS
	esp_err = nvs_commit(handle);
	if (esp_err != ESP_OK)
	{
		printf("app_nvs_clear_sta_creds: Error (%s) NVS commit!\n", esp_err_to_name(esp_err));
		return esp_err;
	}
	nvs_close(handle);

	printf("app_nvs_clear_sta_creds: returned ESP_OK\n");
	return ESP_OK;
}

esp_err_t app_nvs_save_basic_auth_info(char *user_name, char *user_pass)
{
    nvs_handle handle;
    esp_err_t esp_err;

    esp_err = nvs_open(app_nvs_basic_auth_namespace, NVS_READWRITE, &handle);
    if (esp_err != ESP_OK)
    {
        printf("app_nvs_basic_auth_namespace: Error (%s) opening NVS handle!\n", esp_err_to_name(esp_err));
        return esp_err;
    }

    // Set user name
    esp_err = nvs_set_str(handle, "username", user_name);
    if (esp_err != ESP_OK)
    {
        printf("app_nvs_save_sta_creds: Error (%s) setting SSID to NVS!\n", esp_err_to_name(esp_err));
        return esp_err;
    }

    // Set Password
    esp_err = nvs_set_str(handle, "userpass", user_pass);
    if (esp_err != ESP_OK)
    {
        printf("app_nvs_save_sta_creds: Error (%s) setting Password to NVS!\n", esp_err_to_name(esp_err));
        return esp_err;
    }

    return ESP_OK;
}

bool app_nvs_load_basic_auth_info(char *user_name, char *user_pass)
{
    nvs_handle handle;
    esp_err_t esp_err;
    size_t size;
    if (nvs_open(app_nvs_basic_auth_namespace, NVS_READONLY, &handle) == ESP_OK){
        esp_err = nvs_get_str(handle, "username", user_name, &size);
        if (esp_err != ESP_OK)
        {
            printf("app_nvs_load_basic_auth_info: (%s) not found in NVS\n", esp_err_to_name(esp_err));
            return false;
        }
        esp_err = nvs_get_str(handle, "userpass", user_pass, &size);
        if (esp_err != ESP_OK)
        {
            printf("app_nvs_load_basic_auth_info: (%s) not found in NVS\n", esp_err_to_name(esp_err));
            return false;
        }
        return true;
    } else {
        return false;
    }
}

esp_err_t app_nvs_clear_basic_auth_info(void)
{
    nvs_handle handle;
    esp_err_t esp_err;
    ESP_LOGI(TAG, "app_nvs_basic_auth_namespace: Clearing basic authentication info from flash");

    esp_err = nvs_open(app_nvs_basic_auth_namespace, NVS_READWRITE, &handle);
    if (esp_err != ESP_OK)
    {
        printf("app_nvs_clear_basic_auth_info: Error (%s) opening NVS handle!\n", esp_err_to_name(esp_err));
        return esp_err;
    }

    // Erase credentials
    esp_err = nvs_erase_all(handle);
    if (esp_err != ESP_OK)
    {
        printf("app_nvs_clear_basic_auth_info: Error (%s) erasing basic authentication info!\n", esp_err_to_name(esp_err));
        return esp_err;
    }

    // Commit clearing from NVS
    esp_err = nvs_commit(handle);
    if (esp_err != ESP_OK)
    {
        printf("app_nvs_clear_basic_auth_info: Error (%s) NVS commit!\n", esp_err_to_name(esp_err));
        return esp_err;
    }
    nvs_close(handle);

    printf("app_nvs_clear_basic_auth_info: returned ESP_OK\n");
    return ESP_OK;
}


