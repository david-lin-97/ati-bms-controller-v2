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
#include "ExternalPairingProcess.h"
#include "Adc.h"


#define REGRISTERED_CELLS_MAX                              64
#define REGISTERED_DEFAULT_CELLS                           4
#define GREEN_LED_STATUS_ON                                0x00
#define GREEN_LED_STATUS_WIFI                              0x01

typedef enum
{
    POWER_SUPPLY_BATTERY =0,
    POWER_SUPPLY_EXTERNAL,
    POWER_SUPPLY_BPU
}PowerSupply_e;

typedef enum
{
    SERIAL_RS232 =0,
    SERIAL_RS485
}ExternalHwSerialType_e;

typedef enum
{
    IO_OUTPUT_CONFIG1 = 1,
    IO_OUTPUT_CONFIG2,
    IO_OUTPUT_CONFIG3
}IO_OutputConfType_e;

typedef enum
{
    IO_INPUT_CONFIG1 = 1,
    IO_INPUT_CONFIG2,
    IO_INPUT_CONFIG3
}IO_InputConfType_e;

typedef struct{
        char *controlSerialNumber;
        char *deviceName;
        uint8_t  maximumAllowedPairedCells;
        PowerSupply_e powerSupply;
        ExternalHwSerialType_e serialType;
        uint8_t  rs485TerminatorEnable;
        uint16_t currentSensorType;
        uint8_t currentBaseline;
        IO_OutputConfType_e out1Config;
        IO_OutputConfType_e out2Config;
        IO_InputConfType_e in1Config;
        uint8_t csMultiplier;
}ControllerDeviceInfo_t;

typedef struct{
//        uint8_t control_shunt_status;
//        uint8_t control_alarm_status;
        uint8_t control_sleep_status;
}ControlStatus_t;

typedef struct{
        bool is_cell_voltage_update;
        bool is_cell_balance_threshold_update;
        bool is_cell_resistance_update;
        bool is_cell_voltage_hysteresis_update;
        bool is_ntc_resistance_update;
        bool is_ntc_resistance_hysteresis_update;
        bool is_shunt_ntc_update;
        bool is_sleep_voltage_threshold_update;
}updateStatusConfig_t;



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

bool CtrlMngrUpdateConfigParam (int type, int *value);

//void CtrlMngrWriteToFlash(NVM_KeyString_Index index, uint16_t val );

//int32_t *CtrlMangrGetNvmData();

void SetCellModulesToSleep();
void CtrlMngrAnalysedCellMod();

ControllerDeviceInfo_t *CtrlMngrControlInfo();
void CtrlMngrLedStatusUpdate();
void CtrlMngrRestartController();

updateStatusConfig_t *get_config_status_update();

#endif /* MAIN_CONTROLMANAGER_H_ */
