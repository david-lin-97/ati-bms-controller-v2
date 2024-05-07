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
// Activate this define when you want to run a dummy cell data.
//#define DUMMY_CELL_DATA_TEST                               1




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
        uint16_t current_baseline_low;
        uint16_t current_baseline_high;
        IO_OutputConfType_e out1Config;
        IO_OutputConfType_e out2Config;
        IO_InputConfType_e in1Config;
        uint8_t csMultiplier;

        const char *controller_fw_version;
        char radio_fw_version[40];

}ControllerDeviceInfo_t;

typedef struct{
        uint16_t counter_error;
        uint16_t counter_error_saved;
        uint16_t counter;
}checksum_error_t;

typedef struct{
        checksum_error_t checksum_monitor; // checksum check from cells to controller modules.
//        checksum_error_t controller_checksum_monitor; // checksum check from controller to cell modules.
}control_system_alarm_t;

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

typedef enum {
    SYSTEMFAULT_CHECKSUMERROR = 0,
    SYSTEMFAULT_BPU_COMMUNICATION_STATUS,
    SYSTEM_FAULT_MAX_INDEX
}system_fault_index_e;

static char* m_controller_system_fault_title[] = {
        "Checksum error",
        "BPU communication"
};

typedef struct{
        int   id;
        char* title;
        int   status;
        char* description;
}system_fault_t;



void CtrlMngrInit();

char *CtrlMngrGetDeviceSrn();
char *CtrlMngrGetFirmwareVer();

cell_data_t CtrlMngrGetCellData( uint8_t cellid );
cell_data_t *CtrlMngrGetCellData2(uint8_t cellid);
//bool CtrlMngrSetCellData( CellData_t data );

void CtrlMngrUpdateCellObjects();
void CtrlMngrUpdateEachCellObject(uint8_t cellid);

//ControllerDeviceInfo_t *CtrlMngrGetControlInfo();
//void CtrlMngrSetControlInfo( ControllerDeviceInfo_t info );

void CtrlMngrSetCellid( int cellid );

void CtrlMngrSetNumberCellsPaired(uint8_t num);
uint8_t CtrlMngrGetNumberCellsPaired();
cell_configuration_parameter_t *CtrlMngrGetConfigParam();

void CtrlMngrLoop();

bool CtrlMngrUpdateConfigParam (int type, int *value);

//void CtrlMngrWriteToFlash(NVM_KeyString_Index index, uint16_t val );

//int32_t *CtrlMangrGetNvmData();

void SetCellModulesToSleep();

ControllerDeviceInfo_t *CtrlMngrControlInfo();
void CtrlMngrRestartController();

updateStatusConfig_t *get_config_status_update();

control_system_alarm_t *control_system_alarm();

system_fault_t *get_controller_system_fault(int system_fault_id);

#ifdef DUMMY_CELL_DATA_TEST
void dummy_populating_cells(uint8_t start);
#endif


#endif /* MAIN_CONTROLMANAGER_H_ */
