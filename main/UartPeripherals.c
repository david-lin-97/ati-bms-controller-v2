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



#define CELL_TXD_PIN (GPIO_NUM_4)
#define CELL_RXD_PIN (GPIO_NUM_5)

#define RADIO_CHIP_TXD_PIN (GPIO_NUM_43)
#define RADIO_CHIP_RXD_PIN (GPIO_NUM_44)

static const int RX_BUF_SIZE = 1024;

uint8_t* m_UartDataCell;
uint8_t* m_UartDataBpu;

void uartDeviceInit(void) {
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



void UartPeriCellInit(){

    static const char *UART_CELL_TAG = "UART_CELL_TASK1";
    esp_log_level_set(UART_CELL_TAG, ESP_LOG_INFO);

    m_UartDataCell = (uint8_t*) malloc(RX_BUF_SIZE+1);
    memset(m_UartDataCell, 0, (RX_BUF_SIZE+1));
}

void UartPeriCell()
{
    const int rxBytes = uart_read_bytes(UART_NUM_1, m_UartDataCell, RX_BUF_SIZE, ( 1000 / portTICK_PERIOD_MS ));

    m_UartDataCell[rxBytes] = 0;

    for ( int i = 0; i < rxBytes; i++ )
    {
        CommandCharacter(*m_UartDataCell);
        m_UartDataCell++;
    }
    uart_flush(UART_NUM_1);
}

void UartPeriCellFree()
{
    free(m_UartDataCell);
}


void UartPeriBpuInit()
{
    static const char *UART_BPU_TAG = "UART_BPU_TASK2";
    esp_log_level_set(UART_BPU_TAG, ESP_LOG_INFO);

    m_UartDataBpu = (uint8_t*) malloc(RX_BUF_SIZE+1);
    memset(m_UartDataBpu, 0, (RX_BUF_SIZE+1));

    ESP_LOGI(UART_BPU_TAG, "Start of task2");

}

void UartPeriBpu()
{
    const int rxBytes = uart_read_bytes(UART_NUM_0, m_UartDataBpu, RX_BUF_SIZE, ( 1000 / portTICK_PERIOD_MS ));

    m_UartDataBpu[rxBytes] = 0;

    for ( int i = 0; i < rxBytes; i++ )
    {
        CommandCharacter(*m_UartDataBpu);
        m_UartDataBpu++;
    }
    uart_flush(UART_NUM_0);

}

void UartPeriBpuFree()
{
    free(m_UartDataBpu);
}



