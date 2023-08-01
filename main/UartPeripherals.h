/*
 * UartPeripherals.h
 *
 *  Created on: 09 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_UARTPERIPHERALS_H_
#define MAIN_UARTPERIPHERALS_H_

#define CHECKSUM_ERROR_COUNTER_LIMIT  100

typedef enum{
    UART_NUM_RADIO_CHIP = UART_NUM_0,
    UART_NUM_CELL_MODULES = UART_NUM_1,
    UART_NUM_EXTERNAL_DEVICE = UART_NUM_2,
    UART_NUM_INVALID
}Uart_NumType_t;

typedef enum{
    PROCESSTYPE_RADIO_CHIP = UART_NUM_RADIO_CHIP,
    PROCESSTYPE_CELL_MODULES = UART_NUM_CELL_MODULES,
    PROCESSTYPE_EXTERNAL_DEVICE = UART_NUM_EXTERNAL_DEVICE,
    PROCESSTYPE_CONTROL_MANAGER,
    PROCESSTYPE_HTTPD,
    PROCESSTYPE_ADC,
    PROCESSTYPE_INVALID
}ProcessNumType_t;

typedef enum {
  CHECKSUM_GENERATOR    = 0x00,
  CHECKSUM_CHECKER      = 0x01
}e_checksum;

typedef enum {
  CHECKSUM_ERROR    = 0x00,
  CHECKSUM_OK       = 0x01
}e_checksum_result;


void uart_device_init();

void UartPeripheralRadio();
void UartPeripheralCell();
//void UartPeripheralBpu(uint8_t *uartDataBpu, size_t size  );
void uart_external_event_task();
void uart_cell_event_task();
void uart_radio_event_task();


bool UartTransmitMessage(uint8_t *msg, int size, Uart_NumType_t uartNum);
bool UartPartialTransmitMessage(uint8_t *msg, int size, Uart_NumType_t uartNum);
bool uart_transmit_message(char *cmd, uint16_t *param, uint8_t size, Uart_NumType_t uartNum);
uint16_t checksum_receive(int *data, uint8_t size);

#endif /* MAIN_UARTPERIPHERALS_H_ */
