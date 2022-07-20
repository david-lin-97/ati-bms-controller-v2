/*
 * ControlManager.c
 *
 *  Created on: 2 Mar 2022
 *      Author: Marc.Lozarita
 */


#include <stdio.h>
#include <stdlib.h>

#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_wifi.h"

#include "ControlManager.h"
#include "Http.h"
#include "Adc.h"


#define WAKEUPTIMERINSEC            10
#define WAKEUPTIMER                 WAKEUPTIMERINSEC*1000000 //microseconds

static ControlStatus_t m_ControlStatus;
static ControllerDeviceInfo_t m_device;
static CellData_t m_CellData[REGRISTERED_CELLS_MAX];
static CellConfigParam_t m_configParam;
static uint8_t m_deviceSerialNumFlag;


//static CheckCellData_e m_CheckCellData;
static uint32_t m_totalCellsPaired;              // The total number or paired cells in the bms control module
static char *m_firmwareVer = "0.0.0.1";
static const char *CONTROL_MANAGER_TAG = "CONTROL_MANAGER";
/*
 * Function     : sendControlModToSleep
 * Description  : Puts the control module to deep sleep
 * Parameters   : None
 * Returns      : None
 */
static void sendControlModToSleep()
{
    for (int x = 3; x>0; x--)
    {
        ESP_LOGW(CONTROL_MANAGER_TAG,"Control module sleeping in %d", x );
        vTaskDelay(1000/portTICK_PERIOD_MS);
    }

//    CtrlMngrWriteToFlash(NVM_CONTROL_MOD_SLEEP_STATUS, 1);
    FlashWrite(m_NVM_KeyString[NVM_CONTROL_MOD_SLEEP_STATUS], 1);

    ESP_ERROR_CHECK(esp_wifi_stop());
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(WAKEUPTIMER));
    esp_default_wake_deep_sleep();
    esp_deep_sleep_start();
}


/*
 * Function     : SetCellModulesToSleep
 * Description  : Send all the cell modules to sleep when control module is powered by the battery.
 *                In addition, put control module to sleep.
 * Parameters   : None
 * Returns      : None
 */
void SetCellModulesToSleep()
{
    ESP_LOGW(CONTROL_MANAGER_TAG,"Putting all the cell modules and the control module to sleep.");

    // if the control module is powered by the battery, and one cell module requesting for a sleep, then control module
    // to put all cell modules to sleep.
    if ( (m_device.powerSupply == POWER_SUPPLY_BATTERY_CONNECTED) )
    {
        for ( int x =1; x <= m_totalCellsPaired; x++ )
        {
            if ( m_CellData[x].cellSleepStatus == false )
            {
                SendCellToSleep(x, true);
            }
        }
        sendControlModToSleep();
    }
}

/*
 * Function     : CtrlMngrAnalysedSleepStatus
 * Description  : Checks for how many cell modules are awake. If more than half is still sleeping,
 *              : put the control module back to sleep, otherwise control module proceed as normal.
 * Parameters   :
 * Returns      :
 */
void CtrlMngrAnalysedSleepStatus()
{
    ESP_LOGD(CONTROL_MANAGER_TAG,"m_ControlStatus.control_sleep_status: %d",m_ControlStatus.control_sleep_status);

    int cellFailCntr=0;

    // if the control module is powered by the battery, and one cell module requesting for a sleep, then control module
    // to put all cell modules to sleep.
    if ( (m_device.powerSupply == POWER_SUPPLY_BATTERY_CONNECTED) && (m_ControlStatus.control_sleep_status == true) )
    {
        for ( int x =1; x <= m_totalCellsPaired; x++ )
        {
            // Check if cell is still in sleeping mode by counting the failure response from the upd command.
            if ( m_CellData[x].cellActiveFailureCntr > 0 ){
                cellFailCntr++;
            }
        }

        // If the number of cells that are not responding is greater than half the number of total paired cells, then
        // put the control module to sleep.
        if ( cellFailCntr > ( m_totalCellsPaired / 2 ) ){
            ESP_LOGW(CONTROL_MANAGER_TAG,"Wake up cells not enough. Control module back to sleep. cellFailCntr: %d", cellFailCntr);
            sendControlModToSleep();
        }else{
            ESP_LOGW(CONTROL_MANAGER_TAG,"Control module should be awake from now on....");
            m_ControlStatus.control_sleep_status= false;
//            CtrlMngrWriteToFlash(NVM_CONTROL_MOD_SLEEP_STATUS, 0);
            FlashWrite(m_NVM_KeyString[NVM_CONTROL_MOD_SLEEP_STATUS], 0);
        }
    }
}



/*
 * Function     : getMacAddress
 * Description  : Gets the device mac address and store it to pMacAddress
 * Parameters   : None
 * Returns      : None
 */
static void getMacAddress()
{
    uint8_t mac[6];
    char *pMacAddress;

    ESP_ERROR_CHECK(esp_efuse_mac_get_default(mac));
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA ));

    asprintf(&pMacAddress,"%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5] );
    ESP_LOGI(CONTROL_MANAGER_TAG, "Mac Address: %s", pMacAddress);
    m_device.controlSerialNumber = pMacAddress;

}

void LoadDeviceConfiguration()
{
    uint16_t value;
    uint16_t temp[NVM_TOTAL_KEY];

    for (int i = 0; i < NVM_TOTAL_KEY; i++)
    {
        temp[i] = FlashRead(m_NVM_KeyString[i], &value) ? value: 0xff;
        ESP_LOGI(CONTROL_MANAGER_TAG,"%s : %d",m_NVM_KeyString[i], temp[i]);
    }

    m_totalCellsPaired                    = temp[NVM_TOTAL_CELLSPAIRED];
    m_deviceSerialNumFlag                 = temp[NVM_DEVICE_SERIAL_NUMBER_FLAG];

    m_configParam.maxCellVoltage          = temp[NVM_CELL_VOLT_MAX];
    m_configParam.minCellVoltage          = temp[NVM_CELL_VOLT_MIN];
    m_configParam.maxCellBalanceThreshold = temp[NVM_CELL_BALANCE_THRESHOLD_MAX];
    m_configParam.minCellBalanceThreshold = temp[NVM_CELL_BALANCE_THRESHOLD_MIN];
    m_configParam.maxNtcRes               = temp[NVM_CELL_NTC_RES_MAX];
    m_configParam.minNtcRes               = temp[NVM_CELL_NTC_RES_MIN];
    m_configParam.maxShuntNtc             = temp[NVM_SHUNT_NTC_MAX];
    m_configParam.minShuntNtc             = temp[NVM_SHUNT_NTC_MIN];
    m_configParam.maxCellRes              = temp[NVM_CELL_HIGH_RESISTANCE];
    m_configParam.cellVoltHyst            = temp[NVM_CELL_VOLT_HYST];
    m_configParam.NtcResHyst              = temp[NVM_CELL_NTC_RES_HYST];
    m_configParam.sleepVoltageThreshold   = temp[NVM_CELL_SLEEP_VOLTAGE_THRESH];

    m_device.currentBaseline              = temp[NVM_ADC_BASELINE];
    m_device.currentSensorType            = temp[NVM_ADC_CURRENTSENSORTYPE];
    m_device.powerSupply                  = temp[NVM_POWERSUPPLY];
    m_ControlStatus.control_sleep_status  = temp[NVM_CONTROL_MOD_SLEEP_STATUS];
    m_device.serialType                   = temp[NVM_EXTERNAL_DEVICE_SERIAL_TYPE];
    m_device.rs485TerminatorEnable        = temp[NVM_RS485_TERMINATOR_ENABLE];

}

/*
 * Function     :CtrlMngrInit
 * Description  :Initialise the control manager file
 * Parameters   :
 * Returns      :
 */
void CtrlMngrInit(){
    esp_log_level_set(CONTROL_MANAGER_TAG, ESP_LOG_INFO);
    ESP_LOGI(CONTROL_MANAGER_TAG,"Start of CtrlMngrInit");

    GpioInit();
    AdcCalibrationInit();
    ProcessCommandInit();
    CellDataProcessInit();
    PairingInit();
    BpuPairingProcessInit();

    getMacAddress();

    LoadDeviceConfiguration();

    if ( m_totalCellsPaired == 0xff || m_totalCellsPaired > REGRISTERED_CELLS_MAX){
        ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid total number of paired cells. m_totalCellsPaired: %d", m_totalCellsPaired);
        ESP_LOGW(CONTROL_MANAGER_TAG, "Setting m_totalCellsPaired to 1");
        m_totalCellsPaired = 1;
    }
    ESP_LOGI(CONTROL_MANAGER_TAG,"Total cells paired to this control is: %d", m_totalCellsPaired);

    CtrlMngrUpdateCellObjects();

//    ESP_LOGI(CONTROL_MANAGER_TAG,"Device Serial number: %s", m_device.controlSerialNumber);
    m_device.maximumAllowedPairedCells = REGRISTERED_CELLS_MAX;

    // Default if not set to flash memory
    if (m_ControlStatus.control_sleep_status == 0xff){
        m_ControlStatus.control_sleep_status = false;
    }
    if (m_device.powerSupply == 0xff){
        m_device.powerSupply = POWER_SUPPLY_BATTERY_CONNECTED; //TODO: Default should be from external power supply.
    }
    if (m_device.serialType == 0xff){
        m_device.serialType = SERIAL_RS232;
    }
    if (m_device.currentSensorType == 0xff){
        m_device.currentSensorType = CURRENT_TYPE_200_AMP;
    }
    if (m_device.rs485TerminatorEnable == 0xff){
        m_device.rs485TerminatorEnable = false;
    }
    if (m_deviceSerialNumFlag == 0xff){
        ESP_LOGW(CONTROL_MANAGER_TAG, "Set RFID Address of %s to msp430 chip.", m_device.controlSerialNumber);
        //Send srn command to msp430 chip to set the
        CommandRadioSetRfidAdr();
    }

}
/*
 * Function     : CtrlMngrGetDeviceSrn
 * Description  : Returns the control serial number
 * Parameters   :
 * Returns      : Returns the control serial number
 */
char *CtrlMngrGetDeviceSrn(){
    return m_device.controlSerialNumber;
}

/*
 * Function     : CtrlMngrGetConfigParam
 * Description  :
 * Parameters   :
 * Returns      : Returns the address of m_configParam
 */
CellConfigParam_t *CtrlMngrGetConfigParam()
{
    return &m_configParam;
}

/*
 * Function     :CtrlMngrUpdateCellObjects
 * Description  :Updates the cell objects
 * Parameters   :
 * Returns      :
 */
void CtrlMngrUpdateCellObjects(){

    if ( m_totalCellsPaired > 0){

        for (int x = 0; x < m_totalCellsPaired; x++){
            CtrlMngrSetCellid(x+1);                                //Assigning the cell id sequentially, starting from 1
        }

#ifdef FOR_TESTING
        MAC_TEST_DUMMY_CELL_DATA();
#endif

    }else{
       // do nothing and wait until the device will go to pairing mode.
    }

}


/*
 * Function     :CtrlMngrGetCellData
 * Description  :Cell data to be sent to the BPU controller via MSP 430 radio chip
 * Parameters   :
 * Returns      :
 */
CellData_t CtrlMngrGetCellData(uint8_t cellid){
    ESP_LOGD(CONTROL_MANAGER_TAG,"m_CellData[%d].cellid: %d", cellid, m_CellData[cellid].cellid );
    return m_CellData[cellid];
}

CellData_t *CtrlMngrGetCellData2(uint8_t cellid){
    return &m_CellData[cellid];
}


/*
 * Function     : CtrlMngrSetCellid
 * Description  : sets the cell id for the m_CellData array
 * Parameters   : cellid
 * Returns      : None
 */
void CtrlMngrSetCellid(int cellid){
    m_CellData[cellid].cellid = cellid;
}

/*
 * Function     : CtrlMngrSetNumberCellsPaired
 * Description  : stores the total number of cells paired in the controller
 * Parameters   : number of cells paired
 * Returns      : None
 */
void CtrlMngrSetNumberCellsPaired(uint8_t num)
{
    m_totalCellsPaired = num;
}

/*
 * Function     : CtrlMngrGetNumberCellsPaired
 * Description  : Retrieves the number of cell paired in the controller
 * Parameters   : None
 * Returns      : Number of cells paired in the controller
 */
uint8_t CtrlMngrGetNumberCellsPaired(){
    return m_totalCellsPaired;
}

/*
 * Function     :CtrlMngrUpdateConfigParam
 * Description  :
 * Parameters   :
 * Returns      :
 */
bool CtrlMngrUpdateConfigParam (int type, int value1, int value2)
{
    bool ret = true;

    switch(type)
    {

    case BMS_CTRL_CFG_CELL_VOLT:
    {
        m_configParam.maxCellVoltage = value1;
        m_configParam.minCellVoltage = value2;
        FlashWrite(m_NVM_KeyString[NVM_CELL_VOLT_MAX],m_configParam.maxCellVoltage);
        FlashWrite(m_NVM_KeyString[NVM_CELL_VOLT_MIN],m_configParam.minCellVoltage);
        break;
    }
    case BMS_CTRL_CFG_CRTL_VOLT:
    {
        m_configParam.maxCellBalanceThreshold = value1;
        m_configParam.minCellBalanceThreshold = value2;
        FlashWrite(m_NVM_KeyString[NVM_CELL_BALANCE_THRESHOLD_MAX],m_configParam.maxCellBalanceThreshold);
        FlashWrite(m_NVM_KeyString[NVM_CELL_BALANCE_THRESHOLD_MIN],m_configParam.minCellBalanceThreshold);
        break;
    }
    case BMS_CTRL_CFG_NTC_RES:
    {
        m_configParam.maxNtcRes = value1;
        m_configParam.minNtcRes = value2;
        FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_MAX],m_configParam.maxNtcRes);
        FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_MIN],m_configParam.minNtcRes);
        break;
    }
    case BMS_CTRL_CFG_SHNT_RTC:
    {
        m_configParam.maxShuntNtc = value1;
        m_configParam.minShuntNtc = value2;
        FlashWrite(m_NVM_KeyString[NVM_SHUNT_NTC_MAX],m_configParam.maxShuntNtc);
        FlashWrite(m_NVM_KeyString[NVM_SHUNT_NTC_MIN],m_configParam.minShuntNtc);
        break;
    }
    case BMS_CTRL_CFG_CELL_RES:
    {
        m_configParam.maxCellRes = value1;
        FlashWrite(m_NVM_KeyString[NVM_CELL_HIGH_RESISTANCE],m_configParam.maxCellRes);
        break;
    }
    case BMS_CTRL_CFG_VOLT_HYST:
    {
        m_configParam.cellVoltHyst = value1;
        FlashWrite(m_NVM_KeyString[NVM_CELL_VOLT_HYST],m_configParam.cellVoltHyst);
        break;
    }
    case BMS_CTRL_CFG_NTC_HYST:
    {
        m_configParam.NtcResHyst = value1;
        FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_HYST],m_configParam.NtcResHyst);
        break;
    }
    case BMS_CTRL_CFG_LOW_BATT:
    {
        m_configParam.sleepVoltageThreshold = value1;
        FlashWrite(m_NVM_KeyString[NVM_CELL_SLEEP_VOLTAGE_THRESH],m_configParam.sleepVoltageThreshold);
        break;
    }
    case BMS_CTRL_CFG_LINK_IDLE:
        // nothing to do.... this is radio related stuff.
        break;
    default:
        ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid config type, %d ",type );
        ret = false;
    break;
    }

    return ret;

}

//void CtrlMngrWriteToFlash(NVM_KeyString_Index index, uint16_t val )
//{
//    m_NvmData[index] = val;
//    ESP_LOGI(CONTROL_MANAGER_TAG,"flash key string: %s, %d\n\r",m_NVM_KeyString[index],m_NvmData[index] );
//    FlashWrite( m_NVM_KeyString[index],m_NvmData[index] );
//}

/*
 * Function     :
 * Description  :
 * Parameters   :
 * Returns      :
 */
char *CtrlMngrGetFwVer() {
    return m_firmwareVer;
}

/*
 * Function     : CtrlMngrGetControlInfo
 * Description  : Gets the control device information
 * Parameters   : cellid
 * Returns      : None
 */
ControllerDeviceInfo_t CtrlMngrGetControlInfo(){
    return m_device;
}


void CtrlMngrLoop()
{
    CellDataProcessLoop();
    PairingProcessOp();
    BpuPairingProcessOp();
}
