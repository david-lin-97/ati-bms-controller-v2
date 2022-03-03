
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "string.h"
#include "driver/gpio.h"
#include "nvs_flash.h"
#include "nvs.h"


#include "ProcessCommand.h"





#define CELL_TXD_PIN (GPIO_NUM_4)
#define CELL_RXD_PIN (GPIO_NUM_5)

#define RADIO_CHIP_TXD_PIN (GPIO_NUM_43)
#define RADIO_CHIP_RXD_PIN (GPIO_NUM_44)

static const int RX_BUF_SIZE = 1024;

void nvsInit(void){
    esp_err_t err = nvs_flash_init();

    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // NVS partition was truncated and needs to be erased
        // Retry nvs_flash_init
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK( err );
}

void init(void) {
    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };

    ESP_ERROR_CHECK( uart_driver_install(UART_NUM_1, RX_BUF_SIZE, 0, 0, NULL, 0) );
    ESP_ERROR_CHECK( uart_param_config(UART_NUM_1, &uart_config) );
    ESP_ERROR_CHECK( uart_set_pin(UART_NUM_1, CELL_TXD_PIN, CELL_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );

    ESP_ERROR_CHECK( uart_driver_install(UART_NUM_0, RX_BUF_SIZE, 0, 0, NULL, 0) );
    ESP_ERROR_CHECK( uart_param_config(UART_NUM_0, &uart_config) );
    ESP_ERROR_CHECK( uart_set_pin(UART_NUM_0, RADIO_CHIP_TXD_PIN, RADIO_CHIP_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );
}

int sendData(const char* logName, const char* data)
{
    const int len = strlen(data);
    const int txBytes = uart_write_bytes(UART_NUM_1, data, len);
    ESP_LOGI(logName, "Wrote %d bytes", txBytes);
    return txBytes;
}



static void task1(void *arg)
{
    static const char *UART_CELL_TAG = "UART_CELL_TASK1";
    esp_log_level_set(UART_CELL_TAG, ESP_LOG_INFO);
    uint8_t* data = (uint8_t*) malloc(RX_BUF_SIZE+1);
    memset(data, 0, (RX_BUF_SIZE+1));

    ESP_LOGI(UART_CELL_TAG, "Start of task1");

    while (1)
    {
        const int rxBytes = uart_read_bytes(UART_NUM_1, data, RX_BUF_SIZE, ( 1000 / portTICK_PERIOD_MS ));
        ESP_LOGI(UART_CELL_TAG, "Read %d bytes: '%s'", rxBytes, data);
        data[rxBytes] = 0;

        for ( int i = 0; i < rxBytes; i++ )
        {
        	CommandCharacter(*data);
        	data++;
        }
        uart_flush(UART_NUM_1);
//        vTaskDelay(1000 / portTICK_PERIOD_MS);
        vTaskDelay(portTICK_PERIOD_MS);
    }
    free(data);
}

static void task2(void *arg)
{

    static const char *UART_BPU_TAG = "UART_BPU_TASK2";
    esp_log_level_set(UART_BPU_TAG, ESP_LOG_INFO);
    uint8_t* data = (uint8_t*) malloc(RX_BUF_SIZE+1);
    memset(data, 0, (RX_BUF_SIZE+1));

    ESP_LOGI(UART_BPU_TAG, "Start of task2");

    while (1)
    {
        const int rxBytes = uart_read_bytes(UART_NUM_0, data, RX_BUF_SIZE, ( 1000 / portTICK_PERIOD_MS ));
        ESP_LOGI(UART_BPU_TAG, "Read %d bytes: '%s'", rxBytes, data);
        data[rxBytes] = 0;

        for ( int i = 0; i < rxBytes; i++ )
        {
            CommandCharacter(*data);
            data++;
        }
        uart_flush(UART_NUM_0);

        PairingProcessOp();


        vTaskDelay(portTICK_PERIOD_MS);
    }
    free(data);
}

void app_main(void)
{
    init();
    PairingInit();
    CtrlMngrInit();
    ProcessCommandInit();

    xTaskCreate(task1, "uart_cell", 1024*2, NULL, configMAX_PRIORITIES, NULL);
    xTaskCreate(task2, "uart_bpu", 1024*2, NULL, configMAX_PRIORITIES-1, NULL);
}
