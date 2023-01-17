/*
 * ProcessCommand.h
 *
 *  Created on: 25 Feb 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_PROCESSCOMMAND_H_
#define MAIN_PROCESSCOMMAND_H_

#include "ControlManager.h"
#include "PairingProcess.h"
#include "UartPeripherals.h"
#include "BpuPairingProcess.h"
#include "CellDataProcess.h"

#define CELLBUFFERTRANSMITSIZE                   35 // DON'T CHANGE THIS!!! Changing this needs to change in STM32 as well. under main.h line 134
#define MAX_FAILURE_COUNT                        6
#define MAX_CELLFAILURE_COUNT_RESET              9
#define LINE_TERMINATOR                          "\r\n"

char *m_CommandResult;

//void TransmitPairingReq();
void ProcessCommandLine(char*  commandLine);
void CommandCharacter(uint8_t c);
void CommandCharacterCell(uint8_t c);
void ProcessCommandInit();
bool SendBroadCastPairResp(uint8_t cellid);
bool SendPairingResp(uint8_t cellid);
bool ProcessCommandGetCellUpdate(uint8_t cellId);
bool SendBroadCastStartPair(void);

//void ProcessCommandSetRfidAddress(char *rfidAddress);
void CommandRadioSetRfidAdr(void);
void CommandRadioConfigAdr(void);

void SendCellToSleep(uint8_t cellid, bool sleepStatus);

#endif /* MAIN_PROCESSCOMMAND_H_ */
