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
    UART_NUM_DEBUG = UART_NUM_2
}Uart_NumType_t;


typedef enum{
    ERROR_TRANSMIT_MSG,
    OK_TRANSMIT_MSG
}Msg_type_t;



void uartDeviceInit();

void UartPeripheralBpuInit();
void UartPeripheralBpu();
void UartPeripheralBpuFree();

void UartPeripheralCellInit();
void UartPeripheralCell();
void UartPeripheralCellFree();

void UartPeripheralDebugInit();
void UartPeripheralDebug();
void UartPeripheralDebugFree();

bool uartTransmitMessage(uint8_t *msg, int size, Msg_type_t status, Uart_NumType_t uartNum);

#endif /* MAIN_UARTPERIPHERALS_H_ */
