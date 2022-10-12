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
#include "ControlManager.h"

#define CELL_TXD_PIN       (GPIO_NUM_43)
#define CELL_RXD_PIN       (GPIO_NUM_44)

#define RADIO_CHIP_TXD_PIN (GPIO_NUM_47)
#define RADIO_CHIP_RXD_PIN (GPIO_NUM_48)

#define RS485_TX_PIN       GPIO_NUM_3

//#define RS485_TXD_PIN      (GPIO_NUM_3)
#define RS485_RX_PIN      (GPIO_NUM_2)
#define RS485_TXnRX        (GPIO_NUM_1)

#define RS232_TXD_PIN      (GPIO_NUM_10)
#define RS232_RXD_PIN      (GPIO_NUM_11)

#define BAUDRATE_115200    (115200)
#define BAUDRATE_9600      (9600)

// Timeout threshold for UART = number of symbols (~10 tics) with unchanged state on receive pin
#define RS485_READ_TOUT               (3) // 3.5T * 8 = 28 ticks, TOUT=3 -> ~24..33 ticks
// Read packet timeout
#define RS485_PACKET_READ_TICS        (100 / portTICK_RATE_MS)
#define RS232_PACKET_READ_TICS        (200 / portTICK_PERIOD_MS)

static const int RX_BUF_SIZE = 1024;

static const char *UART_TAG = "UART_TAG";
//static const char *UART_BPU_TAG = "UART_BPU_TASK2";

static ControllerDeviceInfo_t m_ControlDeviceInfo;

void uartDeviceInit(void) {


    m_ControlDeviceInfo = CtrlMngrGetControlInfo();

    esp_log_level_set(UART_TAG, ESP_LOG_INFO);

    const uart_config_t uart_config = {
        .baud_rate = BAUDRATE_115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };

    const uart_config_t uart_cell_config = {
        .baud_rate = BAUDRATE_9600,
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

    // Selection if RS485 or RS232 to be used.
    if (m_ControlDeviceInfo.serialType == SERIAL_RS485)
    {
        const uart_config_t uart_bpu_config = {
            .baud_rate = BAUDRATE_115200,
            .data_bits = UART_DATA_8_BITS,
            .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1,
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            .rx_flow_ctrl_thresh = 122, // Do we need this since HW flow control is disabled????
            .source_clk = UART_SCLK_APB,
            };

        // Configure UART parameters
        ESP_ERROR_CHECK( uart_driver_install(UART_NUM_EXTERNAL_DEVICE, RX_BUF_SIZE, 0, 0, NULL, 0) );
        ESP_ERROR_CHECK( uart_param_config(UART_NUM_EXTERNAL_DEVICE, &uart_bpu_config) );
        // Set UART pins
        ESP_ERROR_CHECK( uart_set_pin(UART_NUM_EXTERNAL_DEVICE, RS485_TX_PIN, RS485_RX_PIN, RS485_TXnRX, UART_PIN_NO_CHANGE) );
        // Set RS485 half duplex mode
        ESP_ERROR_CHECK(uart_set_mode(UART_NUM_EXTERNAL_DEVICE, UART_MODE_RS485_HALF_DUPLEX));

        // Set read timeout of UART TOUT feature
        ESP_ERROR_CHECK(uart_set_rx_timeout(UART_NUM_EXTERNAL_DEVICE, RS485_READ_TOUT));

        // GPIO Pin to enable RS485 Circuitry
        RS485_ENABLE();
    }
    else //RS232
    {
        const uart_config_t uart_bpu_config = {
            .baud_rate = BAUDRATE_9600,
            .data_bits = UART_DATA_8_BITS,
            .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1,
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            .source_clk = UART_SCLK_APB,
            };


        ESP_ERROR_CHECK( uart_driver_install(UART_NUM_EXTERNAL_DEVICE, RX_BUF_SIZE, 0, 0, NULL, 0) );
        ESP_ERROR_CHECK( uart_param_config(UART_NUM_EXTERNAL_DEVICE, &uart_bpu_config) );
        ESP_ERROR_CHECK( uart_set_pin(UART_NUM_EXTERNAL_DEVICE, RS232_TXD_PIN, RS232_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );

        // GPIO Pin to enable RS232 Circuitry
        RS232_ENABLE();
    }
}

/*
 * Function     : UartPeripheralCell
 * Description  : Receiving data through a serial line via RS-232 from the cell modules
 * Parameters   :
 * Returns      :
 */
void UartPeripheralCell()
{
    uint8_t uartDataCell[RX_BUF_SIZE+1];
    uint8_t *ptr;

    memset(uartDataCell, 0, (RX_BUF_SIZE+1));

    const int rxBytes = uart_read_bytes(UART_NUM_CELL_MODULES, uartDataCell, RX_BUF_SIZE, ( RS232_PACKET_READ_TICS ));

    ptr = uartDataCell;
    ESP_LOGD(UART_TAG, "Receive data from the STM32 uart peripheral: %c", (int)uartDataCell);

    uartDataCell[rxBytes] = 0;
    SetCommandLineIndex();

    for ( int i = 0; i < rxBytes; i++ )
    {
        ESP_LOGD(UART_TAG, "Reading CELL uart read bytes: *ptr -> %c", *ptr);
        CommandCharacter(*ptr);
        ptr++;
    }
    ESP_ERROR_CHECK(uart_wait_tx_done(UART_NUM_CELL_MODULES, 1000/portTICK_PERIOD_MS));
    uart_flush(UART_NUM_CELL_MODULES);
}

/*
 * Function     : UartPeripheralRadio
 * Description  : Receiving data through a serial line via RS-232 from the MSP430 chip.
 * Parameters   :
 * Returns      :
 */
void UartPeripheralRadio()
{
    uint8_t uartDataRadio[RX_BUF_SIZE+1];
    uint8_t *ptr;

    const int rxBytes = uart_read_bytes(UART_NUM_RADIO_CHIP, uartDataRadio, RX_BUF_SIZE, ( RS232_PACKET_READ_TICS ));

    ptr = uartDataRadio;

    ESP_LOGD(UART_TAG, "Receive data from the MSP uart peripheral: %c", (int)uartDataRadio);

    uartDataRadio[rxBytes] = 0;
    SetCommandLineIndex();

    for ( int i = 0; i < rxBytes; i++ )
    {

        CommandCharacter(*ptr);
        ptr++;
    }
    ESP_ERROR_CHECK(uart_wait_tx_done(UART_NUM_RADIO_CHIP, 1000/portTICK_PERIOD_MS));
    uart_flush(UART_NUM_RADIO_CHIP);
}

/*
 * Function     : UartPeripheralBpu
 * Description  : Receiving data through a serial line either RS-232 or RS-485 protocol.
 * Parameters   :
 * Returns      :
 */
void UartPeripheralBpu()
{
    uint8_t uartDataBpu[RX_BUF_SIZE+1];
    uint8_t *ptr;
    int rxBytes;

    rxBytes = m_ControlDeviceInfo.serialType == SERIAL_RS485 ?
            uart_read_bytes(UART_NUM_EXTERNAL_DEVICE, uartDataBpu, RX_BUF_SIZE, RS485_PACKET_READ_TICS):
            uart_read_bytes(UART_NUM_EXTERNAL_DEVICE, uartDataBpu, RX_BUF_SIZE, RS232_PACKET_READ_TICS);

    ptr = uartDataBpu;

//    ESP_LOGW(UART_TAG, "Receive data from the BPU uart peripheral: %c", (int)uartDataBpu);

    uartDataBpu[rxBytes] = 0;
    SetCommandLineIndex();

    for ( int i = 0; i < rxBytes; i++ )
    {
        CommandCharacter(*ptr);
        ptr++;
    }
    ESP_ERROR_CHECK(uart_wait_tx_done(UART_NUM_EXTERNAL_DEVICE, 1000/portTICK_PERIOD_MS));
    uart_flush(UART_NUM_EXTERNAL_DEVICE);
}

/*
 * Function     : uartTransmitMessage
 * Description  : Transimitting data through a serial line either RS-232 or RS-485 protocol.
 * Parameters   :
 * Returns      :
 */
bool UartTransmitMessage(uint8_t *msg, int size, Msg_type_t status, Uart_NumType_t uartNum){

    char *sentMsg;
    char *error_msg = "Error";
    bool ret;

    sentMsg = (char*)msg;

    if ( status == ERROR_TRANSMIT_MSG ){
        sentMsg = error_msg;
        size = strlen(sentMsg);
    }

    if ( uart_write_bytes(uartNum, (uint8_t*)sentMsg, size) != size ){
        ret = false;
        ESP_LOGE(UART_TAG, "Failed to send the command in the UART line. Command message: %s",sentMsg);
    }else{
        ret = true;
    }
    return ret;
}


