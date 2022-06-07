/*
 * UartPeripherals.c
 *
 *  Created on: 09 Mar 2022
 *      Author: Marc.Lozarita
 */


#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "string.h"
#include "driver/gpio.h"

#include "ProcessCommand.h"



//#define CELL_TXD_PIN       (GPIO_NUM_4)
//#define CELL_RXD_PIN       (GPIO_NUM_5)

#define CELL_TXD_PIN       (GPIO_NUM_43)
#define CELL_RXD_PIN       (GPIO_NUM_44)

#define DEBUG_TXD_PIN      (GPIO_NUM_3)
#define DEBUG_RXD_PIN      (GPIO_NUM_2)

#define RADIO_CHIP_TXD_PIN (GPIO_NUM_47)
#define RADIO_CHIP_RXD_PIN (GPIO_NUM_48)

static const int RX_BUF_SIZE = 1024;

static const char *UART_CELL_TAG = "UART_CELL_TASK1";
//static const char *UART_BPU_TAG = "UART_BPU_TASK2";

void uartDeviceInit(void) {

    esp_log_level_set(UART_CELL_TAG, ESP_LOG_INFO);

    const uart_config_t uart_config = {
        .baud_rate = 115200,
//        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };

    const uart_config_t uart_cell_config = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };

    ESP_ERROR_CHECK( uart_driver_install(UART_NUM_CELL_MODULES, RX_BUF_SIZE, 0, 0, NULL, 0) );
    ESP_ERROR_CHECK( uart_param_config(UART_NUM_CELL_MODULES, &uart_cell_config) );
    ESP_ERROR_CHECK( uart_set_pin(UART_NUM_CELL_MODULES, CELL_TXD_PIN, CELL_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );

    ESP_ERROR_CHECK( uart_driver_install(UART_NUM_RADIO_CHIP, RX_BUF_SIZE, 0, 0, NULL, 0) );
    ESP_ERROR_CHECK( uart_param_config(UART_NUM_RADIO_CHIP, &uart_config) );
    ESP_ERROR_CHECK( uart_set_pin(UART_NUM_RADIO_CHIP, RADIO_CHIP_TXD_PIN, RADIO_CHIP_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );
}


void UartPeripheralCell()
{
    uint8_t uartDataCell[RX_BUF_SIZE+1];
    uint8_t *ptr;

    memset(uartDataCell, 0, (RX_BUF_SIZE+1));

    const int rxBytes = uart_read_bytes(UART_NUM_CELL_MODULES, uartDataCell, RX_BUF_SIZE, ( 1000 / portTICK_PERIOD_MS ));

    ptr = uartDataCell;
    ESP_LOGD(UART_CELL_TAG, "Receive data from the STM32 uart peripheral: %c", (int)uartDataCell);

    uartDataCell[rxBytes] = 0;

    for ( int i = 0; i < rxBytes; i++ )
    {
        ESP_LOGD(UART_CELL_TAG, "Reading CELL uart read bytes: *ptr -> %c", *ptr);
        CommandCharacter(*ptr);
        ptr++;
    }
    uart_flush(UART_NUM_CELL_MODULES);
}

void UartPeripheralBpu()
{
    uint8_t uartDataBpu[RX_BUF_SIZE+1];
    uint8_t *ptr;

    const int rxBytes = uart_read_bytes(UART_NUM_RADIO_CHIP, uartDataBpu, RX_BUF_SIZE, ( 1000 / portTICK_PERIOD_MS ));

    ptr = uartDataBpu;

    ESP_LOGD(UART_CELL_TAG, "Receive data from the MSP uart peripheral: %c", (int)uartDataBpu);

    uartDataBpu[rxBytes] = 0;

    for ( int i = 0; i < rxBytes; i++ )
    {

        CommandCharacter(*ptr);
        ptr++;
    }
    uart_flush(UART_NUM_RADIO_CHIP);
}

/*
 * Function     : uartTransmitMessage
 * Description  : Serial comm
 * Parameters   :
 * Returns      :
 */
bool uartTransmitMessage(uint8_t *msg, int size, Msg_type_t status, Uart_NumType_t uartNum){

    char *sentMsg;
    char *error_msg = "Error";
    bool ret;

    sentMsg = (char*)msg;

    if ( status == ERROR_TRANSMIT_MSG ){
        sentMsg = error_msg;
        size = strlen(sentMsg);
    }

    if ( !uart_write_bytes(uartNum, (uint8_t*)sentMsg, size) ){
        ret = false;
        ESP_LOGE(UART_CELL_TAG, "Failed to send the command in the UART line. Command message: %s",sentMsg);
    }else{
        ret = true;
    }
    return ret;
}


