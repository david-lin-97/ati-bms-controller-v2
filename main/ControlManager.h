/*
 * ControlManager.h
 *
 *  Created on: 2 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_CONTROLMANAGER_H_
#define MAIN_CONTROLMANAGER_H_

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/uart.h"
#include "esp_log.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "Flash.h"
#include "Peripheral_IO.h"

#include "CellObject.h"
#include "PairingProcess.h"
#include "BpuPairingProcess.h"
#include "ProcessCommand.h"
#include "CellDataProcess.h"


#define REGRISTERED_CELLS_MAX                              64
#define REGISTERED_DEFAULT_CELLS                           4


typedef struct{
        char     *controlSerialNumber;
        uint8_t  maximumAllowedPairedCells;
}ControllerDeviceInfo_t;

typedef struct{
        uint8_t control_shunt_status;
        uint8_t control_alarm_status;
        uint8_t control_sleep_status;
}ControlStatus_t;



void CtrlMngrInit();

char *CtrlMngrGetDeviceSrn();

CellData_t CtrlMngrGetCellData( uint8_t cellid );
CellData_t *CtrlMngrGetCellData2(uint8_t cellid);
//bool CtrlMngrSetCellData( CellData_t data );

void CtrlMngrUpdateCellObjects();
void CtrlMngrUpdateEachCellObject(uint8_t cellid);

//ControllerDeviceInfo_t *CtrlMngrGetControlInfo();
//void CtrlMngrSetControlInfo( ControllerDeviceInfo_t info );

void CtrlMngrSetCellid( int cellid );

void CtrlMngrSetNumberCellsPaired(uint8_t num);
uint8_t CtrlMngrGetNumberCellsPaired();
CellConfigParam_t *CtrlMngrGetConfigParam();

void CtrlMngrLoop();

bool CtrlMngrUpdateConfigParam (int type, int value1, int value2);

void CtrlMngrSetTotalPairedCells(int32_t value); //TODO: Can be deleted.
void CtrlMngrWriteToFlash(NVM_KeyString_Index index, int32_t val );

char *CtrlMngrGetFwVer();

bool LoadFlashMemory();
int32_t *CtrlMangrGetNvmData();

#endif /* MAIN_CONTROLMANAGER_H_ */
