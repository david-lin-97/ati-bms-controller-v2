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

#define CELL_TXD_PIN       (GPIO_NUM_13)
#define CELL_RXD_PIN       (GPIO_NUM_14)

#define DEBUG_TXD_PIN      (GPIO_NUM_43)
#define DEBUG_RXD_PIN      (GPIO_NUM_44)

#define RADIO_CHIP_TXD_PIN (GPIO_NUM_36)
#define RADIO_CHIP_RXD_PIN (GPIO_NUM_37)

static const int RX_BUF_SIZE = 1024;

static const char *UART_CELL_TAG = "UART_CELL_TASK1";
static const char *UART_BPU_TAG = "UART_BPU_TASK2";
static const char *UART_DEBUG_TAG = "UART_DEBUG_TASK3";



uint8_t* m_UartDataCell;
uint8_t* m_UartDataBpu;
uint8_t* m_UartDataDebug;

void uartDeviceInit(void) {
    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };

    ESP_ERROR_CHECK( uart_driver_install(UART_NUM_CELL_MODULES, RX_BUF_SIZE, 0, 0, NULL, 0) );
    ESP_ERROR_CHECK( uart_param_config(UART_NUM_CELL_MODULES, &uart_config) );
    ESP_ERROR_CHECK( uart_set_pin(UART_NUM_CELL_MODULES, CELL_TXD_PIN, CELL_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );

    ESP_ERROR_CHECK( uart_driver_install(UART_NUM_RADIO_CHIP, RX_BUF_SIZE, 0, 0, NULL, 0) );
    ESP_ERROR_CHECK( uart_param_config(UART_NUM_RADIO_CHIP, &uart_config) );
    ESP_ERROR_CHECK( uart_set_pin(UART_NUM_RADIO_CHIP, RADIO_CHIP_TXD_PIN, RADIO_CHIP_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );

//    ESP_ERROR_CHECK( uart_driver_install(UART_NUM_DEBUG, RX_BUF_SIZE, 0, 0, NULL, 0) );
//    ESP_ERROR_CHECK( uart_param_config(UART_NUM_DEBUG, &uart_config) );
//    ESP_ERROR_CHECK( uart_set_pin(UART_NUM_DEBUG, DEBUG_TXD_PIN, DEBUG_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );
}



void UartPeripheralCellInit(){


    esp_log_level_set(UART_CELL_TAG, ESP_LOG_NONE);

    m_UartDataCell = (uint8_t*) malloc(RX_BUF_SIZE+1);
    memset(m_UartDataCell, 0, (RX_BUF_SIZE+1));

    ESP_LOGI(UART_CELL_TAG, "Start of task1");
}

void UartPeripheralCell()
{
    const int rxBytes = uart_read_bytes(UART_NUM_CELL_MODULES, m_UartDataCell, RX_BUF_SIZE, ( 1000 / portTICK_PERIOD_MS ));

//    ESP_EARLY_LOGI(UART_CELL_TAG, "Reading uart read bytes, rxBytes: %d",rxBytes, ESP_LOG_INFO);

    m_UartDataCell[rxBytes] = 0;

    for ( int i = 0; i < rxBytes; i++ )
    {
        ESP_LOGD(UART_CELL_TAG, "Reading CELL uart read bytes");
        CommandCharacter(*m_UartDataCell);
        m_UartDataCell++;

    }
    uart_flush(UART_NUM_CELL_MODULES);
}

void UartPeripheralCellFree()
{
    free(m_UartDataCell);
}


void UartPeripheralBpuInit()
{

    esp_log_level_set(UART_BPU_TAG, ESP_LOG_NONE);

    m_UartDataBpu = (uint8_t*) malloc(RX_BUF_SIZE+1);
    memset(m_UartDataBpu, 0, (RX_BUF_SIZE+1));

    ESP_LOGI(UART_BPU_TAG, "Start of task2");

}

void UartPeripheralBpu()
{

    const int rxBytes = uart_read_bytes(UART_NUM_RADIO_CHIP, m_UartDataBpu, RX_BUF_SIZE, ( 1000 / portTICK_PERIOD_MS ));

//    ESP_EARLY_LOGI(UART_BPU_TAG, "Reading uart read bytes, rxBytes: %d",rxBytes, ESP_LOG_INFO);

    m_UartDataBpu[rxBytes] = 0;

    for ( int i = 0; i < rxBytes; i++ )
    {
        ESP_LOGD(UART_BPU_TAG, "Reading BPU uart read bytes");
        CommandCharacter(*m_UartDataBpu);
        m_UartDataBpu++;
    }
    uart_flush(UART_NUM_RADIO_CHIP);

}

void UartPeripheralBpuFree()
{
    free(m_UartDataBpu);
}

void UartPeripheralDebugInit(){


    esp_log_level_set(UART_DEBUG_TAG, ESP_LOG_NONE);

    m_UartDataDebug = (uint8_t*) malloc(RX_BUF_SIZE+1);
    memset(m_UartDataDebug, 0, (RX_BUF_SIZE+1));

    ESP_LOGI(UART_CELL_TAG, "Start of task3");
}

void UartPeripheralDebug()
{
    const int rxBytes = uart_read_bytes(UART_NUM_DEBUG, m_UartDataDebug, RX_BUF_SIZE, ( 1000 / portTICK_PERIOD_MS ));

//    ESP_EARLY_LOGI(UART_CELL_TAG, "Reading uart read bytes, rxBytes: %d",rxBytes, ESP_LOG_INFO);

    m_UartDataDebug[rxBytes] = 0;

    for ( int i = 0; i < rxBytes; i++ )
    {
        ESP_LOGD(UART_DEBUG_TAG, "Reading Debug uart read bytes");
        CommandCharacter(*m_UartDataDebug);
        m_UartDataDebug++;

    }
    uart_flush(UART_NUM_DEBUG);
}

void UartPeripheralDebugFree()
{
    free(m_UartDataDebug);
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

    // This tag is a little bit confusing since it only tag as cell, however, their is also a case
    //that the transmit message for bpu
//    ESP_EARLY_LOGI(UART_CELL_TAG, "Transmit message --->>>  %s", sentMsg, ESP_LOG_DEBUG);
//    ESP_EARLY_LOGI(UART_CELL_TAG, "Transmit message size: %d", size, ESP_LOG_DEBUG);

    if ( status == ERROR_TRANSMIT_MSG ){
        sentMsg = error_msg;
        size = strlen(sentMsg);
    }

    if ( !uart_write_bytes(uartNum, (uint8_t*)sentMsg, size) ){
        ret = false;
//        ESP_EARLY_LOGI( UART_CELL_TAG, "uart_write_bytes failed");
    }else{
        ret = true;
    }
    vTaskDelay( 10 / portTICK_PERIOD_MS );        // IMPORTANT: Adjusting this task delay might cause some stack overflow error.
                                                   // if need to modify, retest the other functions that calls this method.

    return ret;
}


