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

char *m_CommandResult;

//void TransmitPairingReq();
void ProcessCommandLine(char* commandLine);
void CommandCharacter(uint8_t c);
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
