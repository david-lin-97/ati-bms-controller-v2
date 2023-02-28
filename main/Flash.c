/*
 * Flash.c
 *
 *  Created on: 11 Mar 2022
 *      Author: Marc.Lozarita
 */

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "nvs.h"

#include "Flash.h"

#define MAXIMUM_KEY_LENGTH                       15

static const char *FLASH_TAG = "FLASH MEMORY";

nvs_handle_t m_flashHandler;

static void openNvsHandle()
{
    esp_err_t err;

    // this fuction is using the main flash memory through the esr_partition API.
    err = nvs_open("storage", NVS_READWRITE, &m_flashHandler);
    if ( err != ESP_OK ) {
        ESP_EARLY_LOGE(FLASH_TAG,"Error (%s) opening NVS handle!\n", esp_err_to_name(err), ESP_LOG_ERROR);
    }
}

static void closeNvsHandle()
{
    nvs_close(m_flashHandler);
}

static bool checkKeyLength(const char* key){
    if ( strlen(key) <= MAXIMUM_KEY_LENGTH ){
        return true;
    }
    return false;
}

//static void flushStdout()
//{
//    fflush(stdout);
//}

void FlashInit(void){

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // NVS partition was truncated and needs to be erased
        // Retry nvs_flash_init
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK( err );
    ESP_EARLY_LOGI(FLASH_TAG,"Flash memory initialization successful\n",ESP_LOG_INFO);
}

bool FlashWrite(const char* key, uint16_t value)
//bool FlashWrite(char* key, uint16_t value)
{
    esp_err_t err;
    bool status = true;

    if ( !checkKeyLength(key) ){
        ESP_EARLY_LOGE(FLASH_TAG,"Key string length is invalid.\n\r",ESP_LOG_ERROR);
        return false; // return as false straight away.
    }

    openNvsHandle();

//    err = nvs_set_i32(m_flashHandler, key, value);
    err = nvs_set_u16(m_flashHandler, key, value);

    if ( err == ESP_OK )
    {
        err = nvs_commit(m_flashHandler);
        if ( err != ESP_OK )
        {
            ESP_EARLY_LOGE(FLASH_TAG,"Failed to commit changes to flash memory \n",ESP_LOG_ERROR);
            status = false;
        }
    }else{
        ESP_EARLY_LOGE(FLASH_TAG,"Failed to write to flash memory \n",ESP_LOG_ERROR);
        status = false;
    }

    if (status == false){
        ESP_EARLY_LOGE(FLASH_TAG,"key: %s", key);
    }

    closeNvsHandle();
    return status;
}

bool FlashRead(const char* key, uint16_t *value)
{
    esp_err_t err;
    bool status = true;

    if ( !checkKeyLength(key) ){
        ESP_EARLY_LOGE(FLASH_TAG,"Key string length is invalid. key: %s \n\r",key, ESP_LOG_ERROR);
        return false; // return as false straight away.
    }

    openNvsHandle();

//    err = nvs_get_i32(m_flashHandler, key, value);
    err = nvs_get_u16(m_flashHandler, key, value);

    switch (err)
    {
        case ESP_OK:
        {
            status = true;
            break;
        }
        case ESP_ERR_NVS_NOT_FOUND:
        {
            ESP_EARLY_LOGE( FLASH_TAG,"Value not found in flash memory. Initialize first the key: %s. \n\r",key, ESP_LOG_ERROR );
            status = false;
            break;
        }
        default:{
            status = false;
            ESP_EARLY_LOGE( FLASH_TAG,"Failed to read from flash memory with key: %s. \n\r",key,ESP_LOG_ERROR );
        }
    }

    closeNvsHandle();
    return status;
}

bool FlashWriteString(char* key, char* value)
{
    esp_err_t err;
    bool status = true;

    if ( !checkKeyLength(key) ){
        ESP_EARLY_LOGE(FLASH_TAG,"Key string length is invalid.\n\r",ESP_LOG_ERROR);
        return false; // return as false straight away.
    }

    openNvsHandle();

//    err = nvs_set_i32(m_flashHandler, key, value);
    err = nvs_set_str(m_flashHandler, key, value);

    if ( err == ESP_OK )
    {
        err = nvs_commit(m_flashHandler);
        if ( err != ESP_OK )
        {
            ESP_EARLY_LOGE(FLASH_TAG,"Failed to commit changes to flash memory \n",ESP_LOG_ERROR);
            status = false;
        }
    }else{
        ESP_EARLY_LOGE(FLASH_TAG,"Failed to write to flash memory \n",ESP_LOG_ERROR);
        status = false;
    }

    closeNvsHandle();
    return status;
}

//bool FlashReadString(char* key, char *value)
char *FlashReadString(char* key, char *value)
{
    esp_err_t err;
    bool status = true;
    size_t size;

    if ( !checkKeyLength(key) ){
        ESP_EARLY_LOGE(FLASH_TAG,"Key string length is invalid. key: %s \n\r",key, ESP_LOG_ERROR);
        return false; // return as false straight away.
    }

    openNvsHandle();

//    err = nvs_get_i32(m_flashHandler, key, value);
    err = nvs_get_str(m_flashHandler, key, NULL, &size);

    switch (err)
    {
        case ESP_OK:
        {
            status = true;
            break;
        }
        case ESP_ERR_NVS_NOT_FOUND:
        {
            ESP_EARLY_LOGE( FLASH_TAG,"Value not found in flash memory. Initialize first the key: %s. \n\r",key, ESP_LOG_ERROR );
            status = false;
            break;
        }
        default:{
            status = false;
            ESP_EARLY_LOGE( FLASH_TAG,"Failed to read from flash memory with key: %s. \n\r",key,ESP_LOG_ERROR );
            break;
        }
    }

    char *strValue = malloc(size);
    err = nvs_get_str(m_flashHandler, key, strValue, &size);

    switch (err)
    {
        case ESP_OK:
        {
            status = true;
            *value = *strValue;
            break;
        }
        case ESP_ERR_NVS_NOT_FOUND:
        {
            ESP_EARLY_LOGE( FLASH_TAG,"Value not found in flash memory. Initialize first the key: %s. \n\r",key, ESP_LOG_ERROR );
            status = false;
            break;
        }
        default:{
            status = false;
            ESP_EARLY_LOGE( FLASH_TAG,"Failed to read from flash memory with key: %s. \n\r",key,ESP_LOG_ERROR );
        }
    }

    closeNvsHandle();
//    return status;
    return strValue;
}

esp_err_t FlashEraseAllConfiguration(void)
{
//    nvs_handle handle;
    esp_err_t esp_err;
    ESP_EARLY_LOGW(FLASH_TAG, "FlashEraseAll.");

//    esp_err = nvs_open(app_nvs_sta_creds_namespace, NVS_READWRITE, &m_flashHandler);
//    if (esp_err != ESP_OK)
//    {
//        printf("app_nvs_clear_sta_creds: Error (%s) opening NVS handle!\n", esp_err_to_name(esp_err));
//        return esp_err;
//    }

    openNvsHandle();

    // Erase credentials
    esp_err = nvs_erase_all(m_flashHandler);
    if (esp_err != ESP_OK)
    {
        ESP_EARLY_LOGW(FLASH_TAG,"FlashEraseAllConfiguration: Error (%s) erasing configurations!\n", esp_err_to_name(esp_err));
        return esp_err;
    }

    // Commit clearing credentials from NVS
    esp_err = nvs_commit(m_flashHandler);
    if (esp_err != ESP_OK)
    {
        ESP_EARLY_LOGW(FLASH_TAG,"FlashEraseAllConfiguration: Error (%s) NVS commit!\n", esp_err_to_name(esp_err));
        return esp_err;
    }

    closeNvsHandle();
//    nvs_close(m_flashHandler);

    ESP_EARLY_LOGW(FLASH_TAG,"FlashEraseAllConfiguration: returned ESP_OK\n");
    return ESP_OK;
}




//TODO: Need to handle if memory is full or almost full, OR maybe the program will not take that much flash memory..???
