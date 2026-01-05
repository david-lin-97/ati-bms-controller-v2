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
//#include <stdio.h>

#include "ProcessCommand.h"
#include "ControlManager.h"
#include "LedStatusUpdate.h"
#include <CommonStrings.h>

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
#define BAUDRATE_57600     (57600)
#define BAUDRATE_9600      (9600)
#define BAUDRATE_4800      (4800)
#define LINE_TERMINATOR    "\r\n"

// Timeout threshold for UART = number of symbols (~10 tics) with unchanged state on receive pin
#define RS485_READ_TOUT               (3) // 3.5T * 8 = 28 ticks, TOUT=3 -> ~24..33 ticks
// Read packet timeout
#define RS485_PACKET_READ_TICS        (100 / portTICK_RATE_MS)
#define RS232_PACKET_READ_TICS        (200 / portTICK_PERIOD_MS)

static const int RX_BUF_SIZE = 1024;
static const int TX_BUF_SIZE_BPU = 1024;
static QueueHandle_t m_UartExternalQueue;
static QueueHandle_t m_UartCellQueue;
static QueueHandle_t m_UartRadioQueue;
static const char *UART_TAG = "UART_TAG";
extern uint8_t g_alarm_led;

static const double CHECKSUM_COUNTER_LIMIT = 1000;
static const double CHECKSUM_FAIL_COUNTER_PERCENTAGE = 5.0; //in percentage(%).


static uint16_t checksum_send(uint16_t *data, uint8_t size)
{
    uint16_t abs_value;
    uint8_t value_8bit;
    uint16_t check_sum_value=0;

    for (int i = 0; i < size; i++){
        abs_value = abs(*data);
        //get the 8 bit of each data.
        value_8bit = abs_value & 0xFF;
        check_sum_value += value_8bit;
        data++;
    }
    return check_sum_value;
}

uint16_t checksum_receive(int *data, uint8_t size)
{
    uint16_t abs_value;
    uint8_t value_8bit;
    uint16_t checksum_value = 0;
    control_system_alarm_t *info;
    info = control_system_alarm();

    for (int i = 0; i < (size-1); i++){
        ESP_LOGD(UART_TAG,"data: %d",*data);
        abs_value = abs(*data);
        //get the 8 bit of each data.
        value_8bit = abs_value & 0xFF;
        checksum_value += value_8bit;
        data++;
    }

    if (checksum_value == *data){
//        info->checksum_monitor.counter_pass++;
        return CHECKSUM_OK;
    }else{

        info->checksum_monitor.counter_error++;

        ESP_LOGW(UART_TAG,"Checksum error. check_sum_value : %d and received checksum: %d. Checksum error counter: %d. Checksum pass counter: %d",
                checksum_value,
                *data,
                info->checksum_monitor.counter_error,
                info->checksum_monitor.counter);

        return CHECKSUM_ERROR;
    }
}

void check_for_checksum_error()
{
    control_system_alarm_t *info;
    info = control_system_alarm();

    info->checksum_monitor.counter++;

    if ( info->checksum_monitor.counter >= get_checksum_counter_limit() + 1 ) {

        if ( info->checksum_monitor.counter_error >= (uint16_t)get_checksum_counter_error_limit() &&
                get_controller_system_fault(SYSTEMFAULT_CHECKSUMERROR)->status == OK ) {

            ESP_LOGE(UART_TAG,"checksum error counter exceeding the limit.");
            g_alarm_led |= ALARM_LED_CHECKSUMERROR;
            get_controller_system_fault(SYSTEMFAULT_CHECKSUMERROR)->status = FAIL;
            info->checksum_monitor.counter_error_saved = info->checksum_monitor.counter_error;
        }

        info->checksum_monitor.counter = 0;
        info->checksum_monitor.counter_error = 0;
        ESP_LOGD(UART_TAG,"counters exceeds the counter limit of %d. Resetting counters.",(int)get_checksum_counter_limit());
        ESP_LOGD(UART_TAG,"counter: %d, counter_error: %d", info->checksum_monitor.counter, info->checksum_monitor.counter_error);
    }
}

double get_checksum_counter_error_limit(){
    return (CHECKSUM_COUNTER_LIMIT * (double)(CHECKSUM_FAIL_COUNTER_PERCENTAGE / 100));
}

double get_checksum_counter_limit(){
    return CHECKSUM_COUNTER_LIMIT;
}

double get_checksum_percentage() {
    return CHECKSUM_FAIL_COUNTER_PERCENTAGE;
}

void uart_device_init(void) {

    static ControllerDeviceInfo_t *deviceInfo;

    deviceInfo = CtrlMngrControlInfo();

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
		#ifdef EXTERNAL_SWITCH
		.baud_rate = BAUDRATE_9600,
		#else
        .baud_rate = BAUDRATE_4800,
        #endif
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };

    ESP_ERROR_CHECK( uart_driver_install(UART_NUM_CELL, RX_BUF_SIZE, 0, sizeof(QueueHandle_t), &m_UartCellQueue, 0) );
    ESP_ERROR_CHECK( uart_param_config(UART_NUM_CELL, &uart_cell_config) );
    ESP_ERROR_CHECK( uart_set_pin(UART_NUM_CELL, CELL_TXD_PIN, CELL_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );
    ESP_ERROR_CHECK(uart_pattern_queue_reset(UART_NUM_CELL, 50));

    ESP_ERROR_CHECK( uart_driver_install(UART_NUM_RADIO, RX_BUF_SIZE, 0, sizeof(QueueHandle_t), &m_UartRadioQueue, 0) );
    ESP_ERROR_CHECK( uart_param_config(UART_NUM_RADIO, &uart_config) );
    ESP_ERROR_CHECK( uart_set_pin(UART_NUM_RADIO, RADIO_CHIP_TXD_PIN, RADIO_CHIP_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );
    ESP_ERROR_CHECK(uart_pattern_queue_reset(UART_NUM_RADIO, 50));

    // Selection if RS485 or RS232 to be used.
    if (deviceInfo->serialType == SERIAL_RS485)
    {

        const uart_config_t uart_bpu_config = {
            .baud_rate = BAUDRATE_115200,
            .data_bits = UART_DATA_8_BITS,
            .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1,
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
//            .rx_flow_ctrl_thresh = 122, // Do we need this since HW flow control is disabled????
//            .source_clk = UART_SCLK_APB,
            };

        ESP_LOGI(UART_TAG,"Device configured for RS-485 and baudrate set to: %d", uart_bpu_config.baud_rate);

        // Configure UART parameters
        ESP_ERROR_CHECK( uart_driver_install(UART_NUM_EXTERNAL, RX_BUF_SIZE * 2, TX_BUF_SIZE_BPU * 2, sizeof(QueueHandle_t), &m_UartExternalQueue, 0) );
        ESP_ERROR_CHECK( uart_param_config(UART_NUM_EXTERNAL, &uart_bpu_config) );
        // Set UART pins
        ESP_ERROR_CHECK( uart_set_pin(UART_NUM_EXTERNAL, RS485_TX_PIN, RS485_RX_PIN, RS485_TXnRX, UART_PIN_NO_CHANGE) );
        // Set RS485 half duplex mode
        ESP_ERROR_CHECK(uart_set_mode(UART_NUM_EXTERNAL, UART_MODE_RS485_HALF_DUPLEX));
        ESP_ERROR_CHECK(uart_pattern_queue_reset(UART_NUM_EXTERNAL, 50));

        // Set read timeout of UART TOUT feature
//        ESP_ERROR_CHECK(uart_set_rx_timeout(UART_NUM_EXTERNAL_DEVICE, 0));

        // GPIO Pin to disable RS-232 Circuitry
        RS232_DISABLE();
    }
    else //RS232
    {
        const uart_config_t uart_bpu_config = {
            .baud_rate = BAUDRATE_57600,
            .data_bits = UART_DATA_8_BITS,
            .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1,
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            .source_clk = UART_SCLK_APB,
            };

        ESP_LOGW(UART_TAG,"Device configured for RS-232 and baudrate set to: %d", uart_bpu_config.baud_rate);

        ESP_ERROR_CHECK( uart_driver_install(UART_NUM_EXTERNAL, RX_BUF_SIZE * 2, TX_BUF_SIZE_BPU * 2, sizeof(QueueHandle_t), &m_UartExternalQueue, 0) );
        ESP_ERROR_CHECK( uart_param_config(UART_NUM_EXTERNAL, &uart_bpu_config) );
        ESP_ERROR_CHECK( uart_set_pin(UART_NUM_EXTERNAL, RS232_TXD_PIN, RS232_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) );
        ESP_ERROR_CHECK(uart_pattern_queue_reset(UART_NUM_EXTERNAL, 50));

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
//void UartPeripheralCell()
//{
//    uint8_t uartDataCell[RX_BUF_SIZE+1];
//    uint8_t *ptr;
//
//    memset(uartDataCell, 0, (sizeof(uint8_t)*(RX_BUF_SIZE+1)));
//
//    const int rxBytes = uart_read_bytes(UART_NUM_CELL_MODULES, uartDataCell, RX_BUF_SIZE, ( RS232_PACKET_READ_TICS ));
//
//    ptr = uartDataCell;
//    ESP_LOGD(UART_TAG, "Receive data from the STM32 uart peripheral: %c", (int)uartDataCell);
//
//    uartDataCell[rxBytes] = 0;
//
//    for ( int i = 0; i < rxBytes; i++ )
//    {
//        ESP_LOGD(UART_TAG, "Reading CELL uart read bytes: *ptr -> %c", *ptr);
//        CommandCharacterCell(*ptr);
//        ptr++;
//    }
//
//    uart_flush(UART_NUM_CELL_MODULES);
//}

/*
 * Function     : UartPeripheralRadio
 * Description  : Receiving data through a serial line via RS-232 from the MSP430 chip.
 * Parameters   :
 * Returns      :
 */
//void UartPeripheralRadio()
//{
//    uint8_t uartDataRadio[RX_BUF_SIZE+1];
//    uint8_t *ptr;
//
//    memset(uartDataRadio, 0, (sizeof(uint8_t)*(RX_BUF_SIZE+1)));
//
//    const int rxBytes = uart_read_bytes(UART_NUM_RADIO_CHIP, uartDataRadio, RX_BUF_SIZE, ( RS232_PACKET_READ_TICS ));
//
//    ptr = uartDataRadio;
//
//    ESP_LOGD(UART_TAG, "Receive data from the MSP uart peripheral: %c", (int)uartDataRadio);
//
//    uartDataRadio[rxBytes] = 0;
//
//    for ( int i = 0; i < rxBytes; i++ )
//    {
//
//        CommandCharacter(*ptr);
//        ptr++;
//    }
//
//    uart_flush(UART_NUM_RADIO_CHIP);
//
//}

/*
 * Function     : uartTransmitMessage
 * Description  : Transimitting data through a serial line either RS-232 or RS-485 protocol.
 * Parameters   :
 * Returns      :
 */
bool UartTransmitMessage(uint8_t *msg, int size, Uart_NumType_t uartNum){

    bool ret;
    char *xbuffer;
    int outString;

    if (uartNum==UART_NUM_CELL){
        xbuffer = calloc(CELLBUFFERTRANSMITSIZE,sizeof(char));
        snprintf(xbuffer,CELLBUFFERTRANSMITSIZE,"%s%s",msg,LINE_TERMINATOR);
        outString = CELLBUFFERTRANSMITSIZE;
    }else{
        outString=asprintf(&xbuffer,"%s%s",msg,LINE_TERMINATOR);
    }

    if (uartNum == UART_NUM_EXTERNAL){
        vTaskDelay(25/portTICK_PERIOD_MS);
    }

    if ( uart_write_bytes(uartNum, (uint8_t*)xbuffer, outString) != outString ){
        ret = false;
        ESP_LOGE(UART_TAG, "Failed to send the command in the UART line. Command message: %s", xbuffer);
    }else{
        ret = true;
    }

    if (uartNum == UART_NUM_EXTERNAL){
        ESP_ERROR_CHECK(uart_wait_tx_done(UART_NUM_EXTERNAL, portMAX_DELAY));
        ESP_ERROR_CHECK(uart_flush_input(UART_NUM_EXTERNAL));
    }
    free(xbuffer);

    return ret;
}

/*
 * Function     : uart_transmit_message
 * Description  : Transimitting data through a serial line from controller module to cell module.
 *                Appends the checksum number to be sent out to the cell modules.
 * Parameters   :
 * Returns      :
 */
bool uart_transmit_message(char *cmd, uint16_t *p_data_value, uint8_t size, Uart_NumType_t uartNum)
{
    bool ret;
    char *p_xbuffer = "";
    char *p_ybuffer = "";
    int outString;
    uint16_t *p_data = p_data_value;

    if (uartNum==UART_NUM_CELL){
        p_xbuffer = calloc(CELLBUFFERTRANSMITSIZE,sizeof(char));
        strcpy(p_xbuffer, cmd);

        for (int i = 0; i < size; i++){
            asprintf(&p_ybuffer," %d",*p_data);
            ESP_LOGD(UART_TAG,"temp:%s",p_ybuffer);
            strcat(p_xbuffer, p_ybuffer);
            ESP_LOGD(UART_TAG,"string: %s",p_xbuffer);
            p_data++;
            free(p_ybuffer);
        }

        asprintf(&p_ybuffer," %d",checksum_send(p_data_value, size));
        strcat(p_xbuffer, p_ybuffer);
        ESP_LOGD(UART_TAG,"message to transmit: %s",p_xbuffer);
        strcat(p_xbuffer,LINE_TERMINATOR);
        outString = CELLBUFFERTRANSMITSIZE;
        free(p_ybuffer);

    }else{
        ESP_LOGE(UART_TAG, "Invalid UART number.");
        return false;
    }

    if ( uart_write_bytes(UART_NUM_CELL, (uint8_t*)p_xbuffer, outString) != outString ){
        ret = false;
        ESP_LOGE(UART_TAG, "Failed to send the command in the UART line. Command message: %s", p_xbuffer);
    }else{
        ret = true;
    }

//    ESP_ERROR_CHECK(uart_wait_tx_done(UART_NUM_CELL_MODULES, portMAX_DELAY));

    free(p_xbuffer);
    return ret;
}

/*
 * Function     : UartPartialTransmitMessage
 * Description  : Transmit partial data through a serial line either RS-232 or RS-485 protocol.
 * Parameters   :
 * Returns      :
 */
bool UartPartialTransmitMessage(uint8_t *msg, int size, Uart_NumType_t uartNum){

    bool ret;

    if (uartNum == UART_NUM_EXTERNAL){
        vTaskDelay(25/portTICK_PERIOD_MS);
    }

    if ( uart_write_bytes(uartNum, (uint8_t*)msg, size) != size ){
        ret = false;
        ESP_LOGE(UART_TAG, "Failed to send the data to the UART. message: %s", msg);
    }else{
        ret = true;
    }

    if (uartNum == UART_NUM_EXTERNAL){
        ESP_ERROR_CHECK(uart_wait_tx_done(UART_NUM_EXTERNAL, portMAX_DELAY));
        ESP_ERROR_CHECK(uart_flush_input(UART_NUM_EXTERNAL));
    }

    return ret;
}

/*
 * Function     : UartRadioEventTask
 * Description  : Receiving data through a serial line from the radio.
 * Parameters   : None
 * Returns      : None
 */
void uart_radio_event_task(){

    ESP_LOGI(UART_TAG, "UartEventTask. UART Port#: %d", UART_NUM_RADIO);

    uart_event_t event;
    uint8_t* dtmp = (uint8_t*) malloc(RX_BUF_SIZE);
    uint8_t *ptr;
    int rxBytes;

    while (1)
    {
        ESP_LOGD(UART_TAG, "Waiting for event. UART Port#: %d", UART_NUM_RADIO);

            if(xQueueReceive(m_UartRadioQueue, (void * )&event, (TickType_t)portMAX_DELAY)) {
                memset(dtmp,0,sizeof(uint8_t)*RX_BUF_SIZE);
                ESP_LOGD(UART_TAG, "uart[%d] event: %d", UART_NUM_RADIO,event.type);
                switch(event.type) {

                   case UART_DATA:

                       rxBytes = uart_read_bytes(UART_NUM_RADIO, dtmp, event.size, portMAX_DELAY);
                       ESP_LOGD(UART_TAG, "[UART DATA]: %s, size: %d, rxBytes: %d", dtmp, event.size, rxBytes);
                       if (rxBytes < 3) {
                           ESP_LOGW(UART_TAG, "Ignore received data. Invalid data size. Data: %s, rxBytes: %d", dtmp, rxBytes);
                           break;
                       }

                       ptr = dtmp;
                       dtmp[rxBytes]=0;

                       for ( int i = 0; i < event.size; i++ )
                       {
                           CommandCharacter(*ptr);
                           ptr++;
                       }

                       uart_flush_input(UART_NUM_RADIO);
                       xQueueReset(m_UartRadioQueue);

                       break;
                       //Event of HW FIFO overflow detected
                  case UART_FIFO_OVF:
                      ESP_LOGE(UART_TAG, "hw fifo overflow");
                      uart_flush_input(UART_NUM_RADIO);
                      xQueueReset(m_UartRadioQueue);
                      break;
                  //Event of UART ring buffer full
                  case UART_BUFFER_FULL:
                     ESP_LOGE(UART_TAG, "ring buffer full");
                     uart_flush_input(UART_NUM_RADIO);
                     xQueueReset(m_UartRadioQueue);
                     break;
                 //Event of UART RX break detected
                  case UART_BREAK:
                     ESP_LOGE(UART_TAG, "uart rx break. Check ex. Baudrate settings.");
                     rxBytes = uart_read_bytes(UART_NUM_RADIO, dtmp, event.size, portMAX_DELAY);
                     ESP_LOGE(UART_TAG, "Radio [UART DATA]: %s, size: %d, rxBytes: %d", dtmp, event.size, rxBytes);
                     uart_flush_input(UART_NUM_RADIO);
                     xQueueReset(m_UartRadioQueue);
                     break;
                  case UART_PARITY_ERR:
                     ESP_LOGE(UART_TAG, "uart parity error");
                     break;
                 //Event of UART frame error
                 case UART_FRAME_ERR:
                     ESP_LOGE(UART_TAG, "uart frame error");
                     break;
                 //UART_PATTERN_DET
                 case UART_PATTERN_DET:
                     ESP_LOGE(UART_TAG, "UART PATTERN DETECTED");
                     break;

                   default:
                       ESP_LOGE(UART_TAG,"Invalid event Type for cell module. event.type: %d",event.type);
                       break;
                }
            }
    }
    free(dtmp);
    dtmp = NULL;
    vTaskDelete(NULL);
}


/*
 * Function     : UartCellEventTask
 * Description  : Receiving data through a serial line from the cell modules.
 * Parameters   : None
 * Returns      : None
 */
void uart_cell_event_task(){

    ESP_LOGI(UART_TAG, "UartEventTask. UART Port#: %d", UART_NUM_CELL);


    uart_event_t event;
    uint8_t* dtmp = (uint8_t*) malloc(RX_BUF_SIZE);
    uint8_t *ptr;
    int rxBytes;

    control_system_alarm()->checksum_monitor.counter_error = 0;
    control_system_alarm()->checksum_monitor.counter = 0;
    control_system_alarm()->checksum_monitor.counter_error_saved = 0;

    while (1)
    {
        ESP_LOGD(UART_TAG, "Waiting for event. UART Port#: %d", UART_NUM_CELL);

            if(xQueueReceive(m_UartCellQueue, (void * )&event, (TickType_t)portMAX_DELAY)) {
                memset(dtmp,0,sizeof(uint8_t)*RX_BUF_SIZE);
                ESP_LOGD(UART_TAG, "uart[%d] event: %d", UART_NUM_CELL,event.type);
                switch(event.type) {

                   case UART_DATA:

                       rxBytes = uart_read_bytes(UART_NUM_CELL, dtmp, event.size, portMAX_DELAY);
                       ESP_LOGD(UART_TAG, "[UART DATA]: %s, size: %d, rxBytes: %d", dtmp, event.size, rxBytes);
                       if (rxBytes < 3) {
                           ESP_LOGW(UART_TAG, "Ignore received data. Invalid data size. Data: %s, rxBytes: %d", dtmp, rxBytes);
                           uart_flush_input(UART_NUM_CELL);
                           xQueueReset(m_UartCellQueue);
                           break;
                       }

                       ptr = dtmp;
                       dtmp[rxBytes]=0;

                       for ( int i = 0; i < event.size; i++ )
                       {
                           CommandCharacterCell(*ptr);
                           ptr++;
                       }

//                       uart_flush_input(UART_NUM_CELL_MODULES);
//                       xQueueReset(m_UartCellQueue);

                       break;
                       //Event of HW FIFO overflow detected
                  case UART_FIFO_OVF:
                      ESP_LOGE(UART_TAG, "hw fifo overflow");
                      uart_flush_input(UART_NUM_CELL);
                      xQueueReset(m_UartCellQueue);
                      break;
                  //Event of UART ring buffer full
                  case UART_BUFFER_FULL:
                     ESP_LOGE(UART_TAG, "ring buffer full");
                     uart_flush_input(UART_NUM_CELL);
                     xQueueReset(m_UartCellQueue);
                     break;
                 //Event of UART RX break detected
                  case UART_BREAK:
                     ESP_LOGE(UART_TAG, "cell module, uart rx break. Check ex. Baudrate settings, or some other noise in the serial line.");
                     rxBytes = uart_read_bytes(UART_NUM_CELL, dtmp, event.size, portMAX_DELAY);
                     ESP_LOGE(UART_TAG, "[UART DATA]: %s, size: %d, rxBytes: %d", dtmp, event.size, rxBytes);
                     uart_flush_input(UART_NUM_CELL);
                     xQueueReset(m_UartCellQueue);
                     break;
                  case UART_PARITY_ERR:
                     ESP_LOGE(UART_TAG, "uart parity error");
                     break;
                 //Event of UART frame error
                 case UART_FRAME_ERR:
                     ESP_LOGE(UART_TAG, "uart frame error");
                     break;
                 //UART_PATTERN_DET
                 case UART_PATTERN_DET:
                     ESP_LOGE(UART_TAG, "UART PATTERN DETECTED");
                     break;

                   default:
                       ESP_LOGE(UART_TAG,"Invalid event Type for cell module. event.type: %d",event.type);
                       break;
                }
            }
    }
    free(dtmp);
    dtmp = NULL;
    vTaskDelete(NULL);
}


/*
 * Function     : UartEventTask
 * Description  : Receiving data through a serial line from the External device either RS-232 or RS-485 protocol.
 * Parameters   : None
 * Returns      : None
 */
void uart_external_event_task(){

    ESP_LOGI(UART_TAG, "UartEventTask. UART Port#: %d", UART_NUM_EXTERNAL);

    uart_event_t event;
    uint8_t* dtmp = (uint8_t*) malloc(RX_BUF_SIZE);
    uint8_t *ptr;
    int rxBytes;

    while (1)
    {
        ESP_LOGD(UART_TAG, "Waiting for event. UART Port#: %d", UART_NUM_EXTERNAL);
        //Waiting for UART event.
        if(xQueueReceive(m_UartExternalQueue, (void * )&event, (TickType_t)portMAX_DELAY)) {
            memset(dtmp,0,sizeof(uint8_t)*RX_BUF_SIZE);
            ESP_LOGD(UART_TAG, "uart[%d] event: %d", UART_NUM_EXTERNAL,event.type);
            switch(event.type) {
            //Event of UART receving data
               /*We'd better handler data event fast, there would be much more data events than
               other types of events. If we take too much time on data event, the queue might
               be full.*/
               case UART_DATA:

                   rxBytes = uart_read_bytes(UART_NUM_EXTERNAL, dtmp, event.size, portMAX_DELAY);
                   ESP_LOGD(UART_TAG, "[UART DATA]: %s, size: %d, rxBytes: %d", dtmp, event.size, rxBytes);
                   if (rxBytes < 3) {
                       ESP_LOGW(UART_TAG, "Ignore received data. Invalid data size. Data: %s, rxBytes: %d", dtmp, rxBytes);
                       break;
                   }

                   ptr = dtmp;
                   dtmp[rxBytes]=0;

                   for ( int i = 0; i < event.size; i++ )
                   {
                       CommandCharacter(*ptr);
                       ptr++;
                   }

                   uart_flush_input(UART_NUM_EXTERNAL);
                   xQueueReset(m_UartExternalQueue);

                   break;
               //Event of HW FIFO overflow detected
               case UART_FIFO_OVF:
                   ESP_LOGE(UART_TAG, "hw fifo overflow");
                   // If fifo overflow happened, you should consider adding flow control for your application.
                   // The ISR has already reset the rx FIFO,
                   // As an example, we directly flush the rx buffer here in order to read more data.
                   uart_flush_input(UART_NUM_EXTERNAL);
                   xQueueReset(m_UartExternalQueue);
                   break;
               //Event of UART ring buffer full
               case UART_BUFFER_FULL:
                   ESP_LOGE(UART_TAG, "ring buffer full");
                   // If buffer full happened, you should consider increasing your buffer size
                   // As an example, we directly flush the rx buffer here in order to read more data.
                   uart_flush_input(UART_NUM_EXTERNAL);
                   xQueueReset(m_UartExternalQueue);
                   break;
               //Event of UART RX break detected
               case UART_BREAK:
                   ESP_LOGE(UART_TAG, "External device, uart rx break. Check ex. Baudrate settings.");
                   rxBytes = uart_read_bytes(UART_NUM_EXTERNAL, dtmp, event.size, portMAX_DELAY);
                   ESP_LOGE(UART_TAG, "[UART DATA]: %s, size: %d, rxBytes: %d", dtmp, event.size, rxBytes);
                   break;
               //Event of UART parity check error
               case UART_PARITY_ERR:
                   ESP_LOGE(UART_TAG, "uart parity error");
                   break;
               //Event of UART frame error
               case UART_FRAME_ERR:
                   ESP_LOGE(UART_TAG, "uart frame error");
                   break;
               //UART_PATTERN_DET
               case UART_PATTERN_DET:
                   ESP_LOGE(UART_TAG, "UART PATTERN DETECTED");
                   // Comment out for now since we are not handling pattern detection. If in the future, we will handle pattern detection then
                   // we can enable this case.
//                   uart_get_buffered_data_len(UART_NUM_EXTERNAL_DEVICE, &buffered_size);
//                   int pos = uart_pattern_pop_pos(UART_NUM_EXTERNAL_DEVICE);
//                   ESP_LOGI(UART_TAG, "[UART PATTERN DETECTED] pos: %d, buffered size: %d", pos, buffered_size);
//                   if (pos == -1) {
//                       // There used to be a UART_PATTERN_DET event, but the pattern position queue is full so that it can not
//                       // record the position. We should set a larger queue size.
//                       // As an example, we directly flush the rx buffer here.
//                       uart_flush_input(UART_NUM_EXTERNAL_DEVICE);
//                   } else {
//                       uart_read_bytes(UART_NUM_EXTERNAL_DEVICE, dtmp, pos, 100 / portTICK_PERIOD_MS);
//                       uint8_t pat[PATTERN_CHR_NUM + 1];
//                       memset(pat, 0, sizeof(pat));
//                       uart_read_bytes(UART_NUM_EXTERNAL_DEVICE, pat, PATTERN_CHR_NUM, 100 / portTICK_PERIOD_MS);
//                       ESP_LOGI(UART_TAG, "read data: %s", dtmp);
//                       ESP_LOGI(UART_TAG, "read pat : %s", pat);
//                   }
                   break;
               //Others
               default:
                   ESP_LOGE(UART_TAG, "UART DEFAULT. uart event type: %d", event.type);
                   break;
            }
        }
    }
    free(dtmp);
    dtmp = NULL;
    vTaskDelete(NULL);
}


