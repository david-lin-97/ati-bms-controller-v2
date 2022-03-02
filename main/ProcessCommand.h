/*
 * ProcessCommand.h
 *
 *  Created on: 25 Feb 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_PROCESSCOMMAND_H_
#define MAIN_PROCESSCOMMAND_H_

#include "ControlManager.h"

//extern int command_recieved;
//extern char msp_uart_rx_string[80];

static void CommandHelp(void);
static void CommandReset(void);
static void CommandRequestData(void);

//void TransmitPairingReq();
void CommandCharacter(uint8_t c);
void ProcessCommandInit();
#endif /* MAIN_PROCESSCOMMAND_H_ */
