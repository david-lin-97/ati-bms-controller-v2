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
        uint16_t ntc_res;
        uint16_t ntc_res_B;
        uint16_t ntc_res_external;
        uint16_t ntc_res_external_B;
        int16_t  current;                        // NOTE: This will only have a value for first cell id, otherwise current value is -999.
        uint8_t cell_active_failure_cntr;           // Counter for failure to get the cell data from the cell module.
        bool cell_alarm_status;
        bool cell_shunt_status;
        bool cell_sleep_request;                   // Sleep request received from the cell module
        bool cell_sleep_status;                    // Sleep status

        BpuState_e bpu_status;
        bool control_shunt;
        bool cell_paired;
        bool bpu_paired;

        // Offset reference.
        int16_t voltage_offset;
        int16_t temperature_offSet;
        int16_t resistance_offSet;

        // Resistance info
        uint16_t post_resistance;
        uint16_t initial_resistance;

        //firmware version for individual cell modules.
        char fwVer[16];

}cell_data_t;

typedef enum
{
    BMS_CELL_CFG_SHUNTING_VOLT    = 0x11,
    BMS_CELL_CFG_CRITICAL_VOLT,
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
    BMS_CELL_CFG_CELL_POST_RESISTANCE,
    BMS_CELL_CFG_CELL_INITIAL_RESISTANCE,
    BMS_CELL_CFG_CALIB_RESET  = 0x32,


    BMS_CONTROL_CFG_POWERSUPPLY = 0x50,
    BMS_CONTROL_CFG_SENSORTYPE,
    BMS_CONTROL_CFG_EXTDEV_SERIAL_TYPE,
    BMS_CONTROL_CFG_TERM_ENABLE,
    BMS_CONTROL_CFG_INPUT1_CONFIGTYPE,
    BMS_CONTROL_CFG_OUTPUT1_CONFIGTYPE,
    BMS_CONTROL_CFG_OUTPUT2_CONFIGTYPE,
    BMS_CONTROL_CFG_SENSOR_MULTIPLIER,

    BMS_CONFIG_END = 0x64  // IMPORTANT: If this changes, then you also need to update CONTROLLER_CONFIG_COMPLETE from the bpu.
}config_type_e;

typedef struct __attribute__((__packed__))
{
   uint16_t max_shunting_cell_voltage;
   uint16_t min_shunting_cell_voltage;
   uint16_t max_critical_cell_voltage_threshold;
   uint16_t min_critical_cell_voltage_threshold;
   uint16_t max_ntc_resistance;
   uint16_t min_ntc_resistance;
   uint16_t max_shunt_ntc;                           //20
   uint16_t min_shunt_ntc;                           //20
   uint16_t cell_volt_hyst;
   uint16_t ntc_resistance_hyst;
   uint16_t sleep_voltage_threshold;

   uint16_t max_shunt_voltage;
   uint16_t ntc_res_offset;
   uint16_t max_cell_resistance;
   uint16_t reserved1;
   uint16_t reserved2;
   uint16_t reserved3;
} cell_configuration_parameter_t;


#endif /* MAIN_CELLOBJECT_H_ */
