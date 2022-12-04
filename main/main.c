

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "string.h"
#include "driver/gpio.h"

#include "UartPeripherals.h"
#include "ControlManager.h"
#include "Http.h"
#include "Adc.h"
#include "Wifi.h"
#include "esp_ota_ops.h"


static void task1(void *arg)
{
    while (1)
    {
        UartPeripheralCell();
        vTaskDelay(10/portTICK_PERIOD_MS);
    }
}

static void task2(void *arg)
{

    while (1)
    {
        UartPeripheralRadio();
        vTaskDelay(10/portTICK_PERIOD_MS);
    }
}

static void task3(void *arg)
{
    UartEventTask();
}

static void task4(void *arg)
{
    while (1)
    {
        CtrlMngrLoop();
        vTaskDelay(50/portTICK_PERIOD_MS);
    }
}

//static void task5(void *arg)
//{
//    http_init();
//    while (1)
//    {
//        vTaskDelay(100/portTICK_PERIOD_MS);
//    }
//}

static void task6(void *arg)
{

    while (1)
    {
        AdcMeasureCurrentLow();
        AdcMeasureCurrentHigh();
        vTaskDelay(20/portTICK_PERIOD_MS);
    }
}

static void task7(void *arg)
{

    while (1)
    {
        if (CtrlMngrGetFlagData()){
            ExternalDeviceGetData();
        }
        vTaskDelay(20/portTICK_PERIOD_MS);
    }
}

static void task8(void *arg)
{

    while (1)
    {
        CheckForPollInInterrupts();
        vTaskDelay(20/portTICK_PERIOD_MS);
    }
}

void app_main(void)
{
    FlashInit();
    CtrlMngrInit();
    wifi_app_start();


//    configMAX_PRIORITIES
//    tskIDLE_PRIORITY
//    configUSE_TIME_SLICING
    xTaskCreate(task1, "uart_cell", 1024*4, NULL, 2, NULL);
    xTaskCreate(task2, "uart_radio", 1024*4, NULL, 4, NULL);
    xTaskCreate(task3, "uart_bpu", 1024*4, NULL, 1, NULL);
    xTaskCreate(task4, "control_manager", 1024*4, NULL, 3, NULL);
//    xTaskCreate(task5, "http_manager", 1024*4, NULL, 6, NULL);
    xTaskCreate(task6, "adc", 1024*2, NULL, 6, NULL);
    xTaskCreate(task7, "uart_bpu_tx", 1024*6, NULL, 4, NULL);
    xTaskCreate(task8, "gpio_interrupt", 1024*2, NULL, 5, NULL);

    InstallIsrService();

    esp_ota_img_states_t state;
    const esp_partition_t *update_partition = esp_ota_get_running_partition();
    esp_ota_get_state_partition(update_partition, &state);

    if (state == ESP_OTA_IMG_PENDING_VERIFY){
        //TODO: Implement a quick self test function to determine if the firmware needs a rollback or not.
        esp_ota_mark_app_valid_cancel_rollback();
    }


}
