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

typedef enum{
    HLP = 0,
    RST,
    RTP,
    NFO,
    VER,
    IDT,
    UPD,
    RPD,
    RCD,
    RSP,
    PST,
    SRN,
    ADR,
    CHN,
    PRQ,
    PRP,
    BPR,
    BRP,
    BPP,
    //Engineering commands
    ECC,
    ETP,
    //Engineering commands
    ACK,
    UNK,
    FLW,
    FLR,
    RSM,
    LSD
}CommandTable_e;

char *m_CommandResult;

static void CommandHelp(void);
static void CommandReset(void);
static void CommandResetRadio(void);
static void CommandResetResponse(void);
static void CommandDeviceInfo(void);
static void CommandVersionInfo(void);
static void CommandIdentifyFlash(void);
static void CommandRequestData(void);
static void CommandRequestCellData(void);
static void CommandUpdResponse(void);
static void CommandRequestParameter(void);
static void CommandStartPair(void);
static void CommandSerialNumber(void);
static void CommandAddress(void);
static void CommandChannel(void);
static void CommandPairingRequest(void);
static void CommandPairingResponse(void);
static void CommandBroadCastPairReq(void);
static void CommandBroadCastPairResp(void);
static void CommandBroadCastPairingPaired(void);
static void CommandChangeCellId(void);
static void CommandChangeTotalCellsPaired();
static void CommandAcknowledge(void);
static void CommandUnknown(void);
static void CommandNull(char *str);
static void CommandFlashWrite(void);
static void CommandFlashRead(void);
static void CommandListPeers(void);

//void TransmitPairingReq();
void ProcessCommandLine(char* commandLine);
void CommandCharacter(uint8_t c);
void ProcessCommandInit();
bool SendBroadCastPairResp(uint8_t cellid);
bool SendPairingResp(uint8_t cellid);
bool ProcessCommandGetCellUpdate(uint8_t cellId);
bool SendBroadCastStartPair(void);
#endif /* MAIN_PROCESSCOMMAND_H_ */
