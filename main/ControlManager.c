/*
 * ControlManager.c
 *
 *  Created on: 2 Mar 2022
 *      Author: Marc.Lozarita
 */


#include <stdio.h>
#include <stdlib.h>

#include "esp_log.h"

#include "ControlManager.h"
#include "Http.h"

ControlStatus_t m_ControlStatus;
ControllerDeviceInfo_t m_device;
CellData_t m_CellData[REGRISTERED_CELLS_MAX];

static uint32_t m_totalCellsPaired;              // The total number or paired cells in the bms control module
static char *m_firmwareVer = "0.0.0.1";

static int32_t m_NvmData[NVM_TOTAL_KEY];





static const char *CONTROL_MANAGER_TAG = "CONTROL_MANAGER";

/*
 * Function     :loadFlashMemory
 * Description  :
 * Parameters   :
 * Returns      :
 */
bool LoadFlashMemory()
{
    int32_t value;

    for (int i = 0; i < NVM_TOTAL_KEY; i++)
    {
        if (!FlashRead(m_NVM_KeyString[i], &value))
        {
            return false;
        }
        m_NvmData[i] = value;
    }

    return true;

}

/*
 * Function     :CtrlMangrGetNvmData
 * Description  :
 * Parameters   :
 * Returns      :
 */
int32_t *CtrlMangrGetNvmData()
{
    return m_NvmData;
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





/*
 * Function     :CtrlMngrInit
 * Description  :Initialise the control manager file
 * Parameters   :
 * Returns      :
 */
void CtrlMngrInit(){
    esp_log_level_set(CONTROL_MANAGER_TAG, ESP_LOG_INFO);
    ESP_LOGI(CONTROL_MANAGER_TAG,"Start of CtrlMngrInit");

    int32_t value = 0;

    GpioInit();
    FlashInit();
    ProcessCommandInit();
    CellDataProcessInit();
    PairingInit();
    BpuPairingProcessInit();
    LoadFlashMemory();
    getMacAddress();

    m_totalCellsPaired = REGISTERED_DEFAULT_CELLS;

    // Retrieve the number of cell module paired in this control module
    if ( FlashRead( m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED], &value ) == true )
    {
        m_NvmData[NVM_TOTAL_CELLSPAIRED] = value;
        m_totalCellsPaired = m_NvmData[NVM_TOTAL_CELLSPAIRED];
    }

    ESP_LOGI(CONTROL_MANAGER_TAG,"Total cells paired to this control is: %d", m_totalCellsPaired);

//    ESP_LOGI(CONTROL_MANAGER_TAG,"Device Serial number: %s", m_device.controlSerialNumber);
    m_device.maximumAllowedPairedCells = REGRISTERED_CELLS_MAX;
    m_ControlStatus.control_alarm_status = false;
    m_ControlStatus.control_shunt_status = false;
    m_ControlStatus.control_sleep_status = false;

    CtrlMngrUpdateCellObjects();

//#ifdef test
    if ( m_NvmData[NVM_DEVICE_SERIAL_NUMBER] == 0 )
    {
        ESP_LOGW(CONTROL_MANAGER_TAG, "Setting RFID Address to: %s", m_device.controlSerialNumber);
        //Send srn command to msp430 chip to set the
        CommandRadioSetRfidAdr();
    }
//#endif
}

char *CtrlMngrGetDeviceSrn(){
//    return m_pMacAddress;
    return m_device.controlSerialNumber;
}

/*
 * Function     :CtrlMngrUpdateCellObjects
 * Description  :Updates the cell objects
 * Parameters   :
 * Returns      :
 */
void CtrlMngrUpdateCellObjects(){

    if ( m_totalCellsPaired > m_device.maximumAllowedPairedCells )
    {
        //TODO: Go to Fail safe handler...
        return;
    }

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
 * Function     : CtrlMngrSetCellData
 * Description  : Cell data requested from the cell id
 * Parameters   : CellData_t data
 * Returns      : true / false
 */
bool CtrlMngrSetCellData(CellData_t data){


    m_CellData[data.cellid].volt               = data.volt;
    m_CellData[data.cellid].ntcRes             = data.ntcRes;
    m_CellData[data.cellid].ntcRes_B           = data.ntcRes_B;
    m_CellData[data.cellid].resistance         = data.resistance;
    m_CellData[data.cellid].NtcResistanceEXT   = data.NtcResistanceEXT;
    m_CellData[data.cellid].NtcResistanceEXT_B = data.NtcResistanceEXT_B;
    if ( data.cellid == 0 ){
        m_CellData[data.cellid].current            = data.current;           // Current value will only be appended at the first cell module.
    }else{
        m_CellData[data.cellid].current            = 0;
    }

    m_CellData[data.cellid].cellShuntStatus        = data.cellShuntStatus;
    m_CellData[data.cellid].cellAlarmStatus        = data.cellAlarmStatus;
    m_CellData[data.cellid].cellSleepStatus        = data.cellSleepStatus;

    ESP_EARLY_LOGD(CONTROL_MANAGER_TAG,"Set cell ID successful", ESP_LOG_DEBUG );
    return true;
}

/*
 * Function     : CtrlMngrSetCellData
 * Description  : Cell data requested from the cell id
 * Parameters   : CellData_t data
 * Returns      : true / false
 */
//bool CtrlMngrSetCellPairStatus(CellData_t data){
//
//    m_CellData[data.cellid].bpuPaired = data.bpuPaired;
//    m_CellData[data.cellid].cellPaired = data.cellPaired;
//    return true;

///*
// * Function     : CtrlMngrSetControlStatus
// * Description  : Set the shunt and the alarm status
// * Parameters   : CellData_t data
// * Returns      : None
// */
//void CtrlMngrSetControlStatus(CellData_t data){
//
//    m_CellData[data.cellid].controlAlarmStatus = data.controlAlarmStatus;
//    m_CellData[data.cellid].controlShuntStatus = data.controlShuntStatus;
//}

void CtrlMngrSetCellid(int cellid){
    m_CellData[cellid].cellid = cellid;
}

/*
 * Function     :CtrlMngrGetControlInfo
 * Description  :
 * Parameters   :
 * Returns      :
 */
//ControllerDeviceInfo_t *CtrlMngrGetControlInfo(){
//    return &m_device;
//}
//
///*
// * Function     :CtrlMngrSetControlInfo
// * Description  :
// * Parameters   :
// * Returns      :
// */
//void CtrlMngrSetControlInfo(ControllerDeviceInfo_t info){
//    m_device.controlSerialNumber = info.controlSerialNumber;
//}

/*
 * Function     :
 * Description  :
 * Parameters   :
 * Returns      :
 */
void CtrlMngrSetNumberCellsPaired(uint8_t num)
{
    m_totalCellsPaired = num;
}

/*
 * Function     :
 * Description  :
 * Parameters   :
 * Returns      :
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

    switch(type)
    {
//    case CELL_CFG_BALANCE_THRESHOLD:
    case BMS_CTRL_CFG_CELL_VOLT:
        m_NvmData[NVM_CELL_BALANCE_THRESHOLD] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_BALANCE_THRESHOLD], m_NvmData[NVM_CELL_BALANCE_THRESHOLD] );
        break;

//    case CELL_CFG_VOLT_MIN_MAX:
    case BMS_CTRL_CFG_CRTL_VOLT:
        m_NvmData[NVM_CELL_VOLT_MAX] = value1;
        m_NvmData[NVM_CELL_VOLT_MIN] = value2;
        FlashWrite( m_NVM_KeyString[NVM_CELL_VOLT_MAX], m_NvmData[NVM_CELL_VOLT_MAX] );
        FlashWrite( m_NVM_KeyString[NVM_CELL_VOLT_MIN], m_NvmData[NVM_CELL_VOLT_MIN] );
        break;

//    case CELL_CFG_SHUNT_MANAGE:
    case BMS_CTRL_CFG_SHNT_RTC:
        //TODO
        break;

//    case CELL_CFG_TEMP_MANAGE:
    case BMS_CTRL_CFG_NTC_RES:
        //TODO
        break;

//    case CELL_CFG_HIGH_RESISTANCE:
    case BMS_CTRL_CFG_CELL_RES:
        m_NvmData[NVM_CELL_HIGH_RESISTANCE] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_HIGH_RESISTANCE], m_NvmData[NVM_CELL_HIGH_RESISTANCE] );
        break;

//    case CELL_CFG_VOLT_HYST:
    case BMS_CTRL_CFG_VOLT_HYST:
        m_NvmData[NVM_CELL_VOLT_HYST] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_VOLT_HYST], m_NvmData[NVM_CELL_VOLT_HYST] );
        break;

//    case CELL_CFG_NTC_HYST:
    case BMS_CTRL_CFG_NTC_HYST:
        m_NvmData[NVM_CELL_RESISTANCE_HYST] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_RESISTANCE_HYST], m_NvmData[NVM_CELL_RESISTANCE_HYST] );
        break;

//    case CELL_CFG_SLEEP_VOLTAGE_THRESH:
    case BMS_CTRL_CFG_LOW_BATT:
        m_NvmData[NVM_CELL_SLEEP_VOLTAGE_THRESH] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_SLEEP_VOLTAGE_THRESH], m_NvmData[NVM_CELL_SLEEP_VOLTAGE_THRESH] );
        break;

    case BMS_CTRL_CFG_LINK_IDLE:
        //TODO
        break;
    default:
        ESP_LOGW(CONTROL_MANAGER_TAG, "Invalid config type, %d ",type );
        return false;
    break;
    }

    ESP_LOGI(CONTROL_MANAGER_TAG,"Device configuration update done" );
    return true;

}

void CtrlMngrSetTotalPairedCells(int32_t value) //TODO: Can be deleted.
{
    m_NvmData[NVM_TOTAL_CELLSPAIRED] = value;
    FlashWrite( m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED],m_NvmData[NVM_TOTAL_CELLSPAIRED] );
}

void CtrlMngrWriteToFlash(NVM_KeyString_Index index, int32_t val )
{
    m_NvmData[index] = val;
    ESP_LOGI(CONTROL_MANAGER_TAG,"flash key string: %s, %d\n\r",m_NVM_KeyString[index],m_NvmData[index] );
    FlashWrite( m_NVM_KeyString[index],m_NvmData[index] );
}

/*
 * Function     :
 * Description  :
 * Parameters   :
 * Returns      :
 */
char *CtrlMngrGetFwVer() {
    return m_firmwareVer;
}

void CtrlMngrLoop()
{
    CellDataProcessLoop();
    PairingProcessOp();
    BpuPairingProcessOp();
}




