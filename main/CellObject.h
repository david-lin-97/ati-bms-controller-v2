/*
 * CellObject.h
 *
 *  Created on: 2 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_CELLOBJECT_H_
#define MAIN_CELLOBJECT_H_

#include <stdio.h>
#include <stdbool.h>

typedef enum
{
    BPU_STATE_DISCHARGING = 0,
    BPU_STATE_CHARGING,
    BPU_STATE_CHARGED,
    BPU_STATE_DISCONNECTED,
    BPU_STATE_TOTAL
}BpuState_e;

typedef struct{
        uint8_t cellid;
        uint16_t volt;
        uint16_t resistance;
        uint16_t ntcRes;
        uint16_t ntcRes_B;
        uint16_t NtcResistanceEXT;
        uint16_t NtcResistanceEXT_B;
        int16_t  current;                        // NOTE: This will only have a value for first cell id, otherwise current value is -999.
        uint16_t cellActiveFailureCntr;          // Counter for failure to get the cell data from the cell module.
        bool cellAlarmStatus;
        bool cellShuntStatus;
        bool cellSleepStatus;
        BpuState_e bpuStatus;
//        bool controlAlarmStatus;
        bool shuntStatus;
        bool sleepStatus;
        bool cellPaired;
        bool bpuPaired;
}CellData_t;

// Same enum structure from the cell modules
//typedef enum
//{
//    CELL_CFG_BALANCE_THRESHOLD    = 17,
//    CELL_CFG_VOLT_MIN_MAX,
//    CELL_CFG_SHUNT_MANAGE,
//    CELL_CFG_TEMP_MANAGE,
//    CELL_CFG_HIGH_RESISTANCE,
//    CELL_CFG_VOLT_HYST    = 33,
//    CELL_CFG_NTC_HYST,
//    CELL_CFG_SLEEP_VOLTAGE_THRESH,
//    BMS_CTRL_CFG_LINK_IDLE    = 37
//}CellConfigType_e;

typedef enum
{
    BMS_CTRL_CFG_CELL_VOLT    = 0x11,
    BMS_CTRL_CFG_CRTL_VOLT,
    BMS_CTRL_CFG_NTC_RES,
    BMS_CTRL_CFG_SHNT_RTC,
    BMS_CTRL_CFG_CELL_RES,
    BMS_CTRL_CFG_VOLT_HYST    = 0x21,
    BMS_CTRL_CFG_NTC_HYST,
    BMS_CTRL_CFG_LOW_BATT,
    BMS_CTRL_CFG_LINK_IDLE    = 0x25
}CellConfigType_e;

typedef struct __attribute__((__packed__))
{
   uint16_t maxCellVoltage;
   uint16_t minCellVoltage;
   uint16_t maxCellBalanceThreshold;
   uint16_t minCellBalanceThreshold;
   uint16_t maxNtcRes;
   uint16_t minNtcRes;
   uint16_t maxShuntNtc;                           //20
   uint16_t minShuntNtc;                           //20
   uint16_t cellVoltHyst;
   uint16_t NtcResHyst;
   uint16_t sleepVoltageThreshold;

   uint16_t maxShuntVoltage;
   uint16_t NtcResOffset;
   uint16_t maxCellRes;
   uint16_t reserved1;
   uint16_t reserved2;
   uint16_t reserved3;
} CellConfigParam_t;



void GetData();
void SetData();


#endif /* MAIN_CELLOBJECT_H_ */
