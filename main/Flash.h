/*
 * Flash.h
 *
 *  Created on: 11 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_FLASH_H_
#define MAIN_FLASH_H_


void FlashInit(void);
bool FlashWrite(char* key, uint16_t value);
bool FlashRead(char* key, uint16_t *value);
bool FlashWriteString(char* key, char* value);
//bool FlashReadString(char* key, char *value);
char* FlashReadString(char* key, char *value);


typedef enum {
    // Key strings for Device Information
    NVM_TOTAL_CELLSPAIRED = 0,
    NVM_DEVICE_SERIAL_NUMBER_FLAG,

    // Key string for Cell Configuration
    NVM_CELL_VOLT_MAX,
    NVM_CELL_VOLT_MIN,
    NVM_CELL_BALANCE_THRESHOLD,
    NVM_CELL_HIGH_RESISTANCE,
    NVM_CELL_VOLT_HYST,
    NVM_CELL_RESISTANCE_HYST,
    NVM_CELL_SLEEP_VOLTAGE_THRESH,
    // key string for adc baseline
    NVM_ADC_BASELINE,
    NVM_ADC_CURRENTSENSORTYPE,
    // Power supply
    NVM_POWERSUPPLY,
    // Sleep status
    NVM_CONTROL_MOD_SLEEP_STATUS,
    NVM_TOTAL_KEY

}NVM_KeyString_Index;

static char* m_NVM_KeyString[] = {

    // Key strings for Device Information
    "TtlCellPaired",                       // 0
    "DeviceSnFlag",                        // 1
    // Key string for Cell Configuration
    "CellVoltMax",                         // 2
    "CellVoltMin",                         // 3
    "BalanceThresh",                       // 4
    "HighResistance",                      // 5
    "VoltHyst",                            // 6
    "NtcResHyst",                          // 7
    "SleepVoltThresh",                     // 8
    // key string for adc baseline
    "AdcBaseline",                         // 9
    "AdcCurrentType",                      // 10
    // Power supply
    "PwrSupply",                           // 11
    "SlpCtrlStatus"                        // 12
};


#endif /* MAIN_FLASH_H_ */
