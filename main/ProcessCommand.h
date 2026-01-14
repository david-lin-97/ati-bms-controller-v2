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
#define MAX_FAILURE_COUNT                        2
#define MAX_CELLFAILURE_COUNT_RESET              3

//#define EXTERNAL_SWITCH

typedef enum {
  CONFIG_NO_UPDATES    = 0x00,
  CONFIG_HW_UPDATES    = 0x01,
  CONFIG_CELL_UPDATES  = 0x02,
  CONFIG_BOTH_UPDATES  = 0x03,
  CONFIG_COMPLETE      = 0x04
}eConfigurationFlag;

//void TransmitPairingReq();
void ProcessCommandLine(char*  commandLine);
void CommandCharacter(uint8_t c);
void CommandCharacterCell(uint8_t c);
void ProcessCommandInit();
bool SendBroadCastPairResp(uint8_t numCells);
bool SendBroadCastStartPair(void);

void CommandStartPair(void);

//void ProcessCommandSetRfidAddress(char *rfidAddress);
void CommandRadioSetRfidAdr(void);
void CommandRadioConfigAdr(void);

void SendCellToSleep(uint8_t cellid, bool sleepStatus);
void ProcessCommandConfigure();

void external_device_command_time_out_callback(void *arg);

#endif /* MAIN_PROCESSCOMMAND_H_ */
