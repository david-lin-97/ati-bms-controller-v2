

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
#include "LedStatusUpdate.h"


static void uart_cell_task(void *arg)
{
    uart_cell_event_task();
//    while (1)
//    {
//        UartPeripheralCell();
//        vTaskDelay(10/portTICK_PERIOD_MS);
//    }
}

static void uart_radio_task(void *arg)
{
    uart_radio_event_task();

//    while (1)
//    {
//        UartPeripheralRadio();
//        vTaskDelay(10/portTICK_PERIOD_MS);
//    }
}

static void uart_external_task(void *arg)
{
    uart_external_event_task();
}

static void control_task(void *arg)
{
    while (1)
    {
        CtrlMngrLoop();
        vTaskDelay(10/portTICK_PERIOD_MS);
    }
}

static void adc_task(void *arg)
{

    while (1)
    {
        adc_measure_current_low();
        adc_measure_current_high();
        status_led_update();
        alarm_led_update();
        vTaskDelay(20/portTICK_PERIOD_MS);
    }
}

static void gpio_ir_task(void *arg)
{

    while (1)
    {
        CheckForGpioInterrupts();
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
    xTaskCreate(uart_cell_task, "uart_cell", 1024*4, NULL, 2, NULL);
    xTaskCreate(uart_radio_task, "uart_radio", 1024*4, NULL, 4, NULL);
    xTaskCreate(uart_external_task, "uart_bpu", 1024*4, NULL, 1, NULL);
    xTaskCreate(control_task, "control_manager", 1024*4, NULL, 3, NULL);
    xTaskCreate(adc_task, "adc", 1024*4, NULL, 6, NULL);
    xTaskCreate(gpio_ir_task, "gpio_interrupt", 1024*2, NULL, 5, NULL);

    InstallIsrService();

    esp_ota_img_states_t state;
    const esp_partition_t *update_partition = esp_ota_get_running_partition();
    esp_ota_get_state_partition(update_partition, &state);

    if (state == ESP_OTA_IMG_PENDING_VERIFY){
        //TODO: Implement a quick self test function to determine if the firmware needs a rollback or not.
        esp_ota_mark_app_valid_cancel_rollback();
    }

	
}
