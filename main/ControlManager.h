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

typedef enum
{
    POWER_SUPPLY_BATTERY_CONNECTED =0,
    POWER_SUPPLY_EXTERNAL,
    POWER_SUPPLY_BPU
}PowerSupply_e;

typedef enum
{
    SERIAL_RS232 =0,
    SERIAL_RS485
}SerialType_e;

typedef struct{
        char     *controlSerialNumber;
        uint8_t  maximumAllowedPairedCells;
        PowerSupply_e powerSupply;
        SerialType_e serialType;
}ControllerDeviceInfo_t;

typedef struct{
//        uint8_t control_shunt_status;
//        uint8_t control_alarm_status;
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

void CtrlMngrWriteToFlash(NVM_KeyString_Index index, uint16_t val );

char *CtrlMngrGetFwVer();

bool LoadFlashMemory();
int32_t *CtrlMangrGetNvmData();

void SetCellModulesToSleep();
void CtrlMngrAnalysedSleepStatus();

ControllerDeviceInfo_t CtrlMngrGetControlInfo();

#endif /* MAIN_CONTROLMANAGER_H_ */
