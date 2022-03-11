
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "string.h"
#include "driver/gpio.h"

//#include "ProcessCommand.h"
#include "UartPeripherals.h"
#include "ControlManager.h"


static void task1(void *arg)
{
    UartPeriCellInit();

    while (1)
    {
        UartPeriCell();
        vTaskDelay(portTICK_PERIOD_MS);
    }
    UartPeriCellFree();
}

static void task2(void *arg)
{

    UartPeriBpuInit();

    while (1)
    {
        UartPeriBpu();
        CtrlMngrLoop();

        vTaskDelay(portTICK_PERIOD_MS);
    }
    UartPeriBpuFree();
}

void app_main(void)
{
    uartDeviceInit();
    CtrlMngrInit();

    xTaskCreate(task1, "uart_cell", 1024*2, NULL, configMAX_PRIORITIES, NULL);
    xTaskCreate(task2, "uart_bpu", 1024*2, NULL, configMAX_PRIORITIES-1, NULL);
}
