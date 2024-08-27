/*
 * Flash.h
 *
 *  Created on: 11 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_FLASH_H_
#define MAIN_FLASH_H_

typedef enum {
    // Key strings for Device Information
    NVM_TOTAL_CELLSPAIRED = 0,
    NVM_DEVICE_SERIAL_NUMBER_FLAG,

    // Key string for Cell Configuration
    NVM_SHUNTING_CELL_VOLT_MAX,
    NVM_SHUNTING_CELL_VOLT_MIN,
    NVM_CRITICAL_CELL_THRESHOLD_MAX,
    NVM_CRITICAL_CELL_THRESHOLD_MIN,
    NVM_CELL_NTC_RES_MAX,
    NVM_CELL_NTC_RES_MIN,
    NVM_SHUNT_NTC_MAX,
    NVM_SHUNT_NTC_MIN,
    NVM_CELL_HIGH_RESISTANCE,
    NVM_CELL_VOLT_HYST,
    NVM_CELL_NTC_RES_HYST,
    NVM_CELL_SLEEP_VOLTAGE_THRESH,
    // key string for adc baseline
    NVM_ADC_BASELINE_LOW,
    NVM_ADC_BASELINE_HIGH,
    NVM_ADC_CURRENTSENSORTYPE,
    // Device Info
    NVM_POWERSUPPLY,
    NVM_CONTROL_MOD_SLEEP_STATUS,
    NVM_EXTERNAL_DEVICE_SERIAL_TYPE,
    NVM_RS485_TERMINATOR_ENABLE,
    NVM_IO_INPUT1_CONFIG,
    NVM_IO_OUTPUT1_CONFIG,
    NVM_IO_OUTPUT2_CONFIG,
    NVM_STATIC_IP_SETTING_FLAG,
    NVM_CS_MULTIPLIER,
    NVM_TOTAL_KEY

}NVM_KeyString_Index;

static const char* m_NVM_KeyString[] = {

    // Key strings for Device Information
    "TtlCellPaired",                       // 0,  m_totalCellsPaired. Total number of cell paired in this control module
    "DeviceSnFlag",                        // 1,  A flag to inform control that the mac address has been written to msp430 chip
    // Key string for Cell Configuration
    "CellVoltMax",                         // 2,  configParam->maxCellVoltage
    "CellVoltMin",                         // 3,  configParam->minCellVoltage
    "BalThreshMax",                        // 4,  configParam->maxCellBalanceThreshold
    "BalThreshMin",                        // 5,  configParam->minCellBalanceThreshold
    "NtcResMax",                           // 6,  configParam->maxNtcRes
    "NtcResMin",                           // 7,  configParam->minNtcRes
    "ShuntNtcMax",                         // 8,  configParam->maxShuntNtc
    "ShuntNtcMin",                         // 9,  configParam->minShuntNtc
    "HighResistance",                      // 10, configParam->maxCellRes
    "CellVoltHyst",                        // 11, configParam->cellVoltHyst
    "NtcResHyst",                          // 12, configParam->NtcResHyst
    "SleepVoltThresh",                     // 13, configParam->sleepVoltageThreshold
    // key string for current sensor baseline
    "AdcBLLow",
    "AdcBLHigh",
    "AdcCurrentType",
    // Device Info
    "PwrSupply",                            // 17
    "SlpCtrlStatus",
    "ExtDevSerialTyp",
    "Rs485TernEn",
    "IOinput1",
    "IOoutput1",
    "IOoutput2",
    "staticIpflag",
    "csMult"
};


void FlashInit(void);
bool FlashWrite(const char* key, uint16_t value);
bool FlashRead(const char* key, uint16_t *value);
bool FlashWriteString(char* key, char* value);
//bool FlashReadString(char* key, char *value);
char* FlashReadString(char* key, char *value);
esp_err_t FlashEraseAllConfiguration(void);


#endif /* MAIN_FLASH_H_ */
