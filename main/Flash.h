/*
 * Flash.h
 *
 *  Created on: 11 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_FLASH_H_
#define MAIN_FLASH_H_


void FlashInit(void);
bool FlashWrite(char* key, int32_t value);
bool FlashRead(char* key, int32_t *value);



enum NVM_KeyString_Index {
    // Key strings for Device Information
    NVM_TOTAL_CELLSPAIRED = 0,
    NVM_DEVICE_SERIAL_NUMBER,

    // Key string for Cell Configuration
    NVM_CELL_VOLT_MAX,
    NVM_CELL_VOLT_MIN,
    NVM_CELL_BALANCE_THRESHOLD,
    NVM_CELL_HIGH_RESISTANCE,
    NVM_CELL_VOLT_HYST,
    NVM_CELL_RESISTANCE_HYST,
    NVM_CELL_SLEEP_VOLTAGE_THRESH,
    NVM_TOTAL_KEY

};

static char* m_NVM_KeyString[] = {

    // Key strings for Device Information
    "TtlCellPaired",
    "DeviceSN",
    // Key string for Cell Configuration
    "CellVoltMax",
    "CellVoltMin",
    "BalanceThresh",
    "HighResistance",
    "VoltHyst",
    "NtcResHyst",
    "SleepVoltThresh",
};


#endif /* MAIN_FLASH_H_ */
