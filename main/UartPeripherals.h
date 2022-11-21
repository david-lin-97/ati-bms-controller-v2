/*
 * UartPeripherals.h
 *
 *  Created on: 09 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_UARTPERIPHERALS_H_
#define MAIN_UARTPERIPHERALS_H_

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


typedef enum{
    ERROR_TRANSMIT_MSG,
    OK_TRANSMIT_MSG
}Msg_type_t;


void uartDeviceInit();

void UartPeripheralRadio();
void UartPeripheralCell();
//void UartPeripheralBpu(uint8_t *uartDataBpu, size_t size  );
void UartEventTask();


bool UartTransmitMessage(uint8_t *msg, int size, Msg_type_t status, Uart_NumType_t uartNum);

#endif /* MAIN_UARTPERIPHERALS_H_ */
