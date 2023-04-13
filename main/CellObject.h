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
    BPU_STATE_UNKNOWN,
    BPU_STATE_TOTAL
}BpuState_e;

typedef struct{
        bool status;
        uint8_t cellid;
        int16_t volt;
        uint16_t resistance;
        uint16_t ntcRes;
        uint16_t ntcRes_B;
        uint16_t NtcResistanceEXT;
        uint16_t NtcResistanceEXT_B;
        int16_t  current;                        // NOTE: This will only have a value for first cell id, otherwise current value is -999.
        uint8_t cellActiveFailureCntr;           // Counter for failure to get the cell data from the cell module.
        bool cellAlarmStatus;
        bool cellShuntStatus;
        bool cellSleepRequest;                   // Sleep request received from the cell module
        bool cellSleepStatus;                    // Sleep status

        BpuState_e bpuStatus;
        bool controlShunt;
        bool cellPaired;
        bool bpuPaired;

        // Offset reference.
        int16_t voltageOffset;
        int16_t tempOffSet;
        int16_t resOffSet;

        //firmware version
        char *fwVer;

}CellData_t;

typedef enum
{
    BMS_CELL_CFG_CELL_VOLT    = 0x11,
    BMS_CELL_CFG_CRTL_VOLT,
    BMS_CELL_CFG_NTC_RES,
    BMS_CELL_CFG_SHNT_RTC,
    BMS_CELL_CFG_CELL_RES,
    BMS_CELL_CFG_VOLT_HYST    = 0x21,
    BMS_CELL_CFG_NTC_HYST,
    BMS_CELL_CFG_LOW_BATT,
    BMS_CELL_CFG_LINK_IDLE    = 0x25,
    BMS_CELL_CFG_CALIB_CELL_VOLT,
    BMS_CELL_CFG_CALIB_CELL_TEMP,
    BMS_CELL_CFG_CALIB_CELL_RESISTANCE,
    BMS_CELL_CFG_CALIB_CELL_CURRENT,

    BMS_CONTROL_CFG_POWERSUPPLY = 0x50,
    BMS_CONTROL_CFG_SENSORTYPE,
    BMS_CONTROL_CFG_EXTDEV_SERIAL_TYPE,
    BMS_CONTROL_CFG_TERM_ENABLE,
    BMS_CONTROL_CFG_INPUT1_CONFIGTYPE,
    BMS_CONTROL_CFG_OUTPUT1_CONFIGTYPE,
    BMS_CONTROL_CFG_OUTPUT2_CONFIGTYPE,
    BMS_CONTROL_CFG_SENSOR_MULTIPLIER,

    BMS_CONFIG_END = 0x64  // IMPORTANT: If this changes, then you also need to update CONTROLLER_CONFIG_COMPLETE from the bpu.
}ConfigType_e;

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


#endif /* MAIN_CELLOBJECT_H_ */
