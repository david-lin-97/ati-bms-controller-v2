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

#define FOR_TESTING                                        1              //TODO: IMPORTANT. Set it to 0 for the real data.
#define REGISTERED_DEFAULT_CELLS                           10




ControlStatus_t m_deviceControlStatus;
ControllerDeviceInfo_t m_device;
CellData_t *m_pstruct;
CellData_t m_CellData[REGRISTERED_CELLS_MAX];
static uint32_t m_totalCellsPaired;              // The total number or paired cells in the bms control module
//static CellConfigParam_t m_DeviceConfigParam;

static int32_t m_NvmData[NVM_TOTAL_KEY];




static const char *CONTROL_MANAGER_TAG = "CONTROL_MANAGER";

#ifdef FOR_TESTING
static void MAC_TEST_DUMMY_CELL_DATA(){

    CellData_t dummydata;

    for ( int x = 0; x < m_totalCellsPaired; x++)
    {
        dummydata.cellid               = x;
        dummydata.volt                 = 3+x;
        dummydata.ntcRes               = 400+x;
        dummydata.ntcRes_B             = 300+x;

        dummydata.NtcResistanceEXT     = 800+x;
        dummydata.NtcResistanceEXT_B   = 900+x;
        dummydata.resistance           = 200+x;
        if (dummydata.cellid == 0){
            dummydata.current          = 100+x;                      // current will only be  updated for the first cell id. The rest will be 0.
        }else{
            dummydata.current          = 0;
        }

        dummydata.shuntStatus          = true;
        dummydata.alarmStatus          = false;
        dummydata.sleepStatus          = false;
        dummydata.cellPaired           = true;
        dummydata.bpuPaired            = true;

        CtrlMngrSetCellData(dummydata);
    }
    ESP_EARLY_LOGI(CONTROL_MANAGER_TAG,"Setting the Dummy data completed.", ESP_LOG_INFO);
}
#endif

/*
 * Function     :loadFlashMemory
 * Description  :
 * Parameters   :
 * Returns      :
 */
static bool loadFlashMemory()
{
    int32_t value;

    for (int i = 0; i < NVM_TOTAL_KEY; i++)
    {
        FlashRead(m_NVM_KeyString[i], &value);
        m_NvmData[i] = value;
    }

    return true;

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
    int32_t value;

    value = 0;

    GpioInit();

    FlashInit();

    ProcessCommandInit();
    PairingInit();
    BpuPairingProcessInit();

    loadFlashMemory();

    m_totalCellsPaired = REGISTERED_DEFAULT_CELLS;

    // Retrieve the number of cell module paired in this control module
    if ( FlashRead( m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED], &value ) == true )
    {
        m_NvmData[NVM_TOTAL_CELLSPAIRED] = value;
        m_totalCellsPaired = m_NvmData[NVM_TOTAL_CELLSPAIRED];

    }
    if ( m_NvmData[NVM_TOTAL_CELLSPAIRED] >= 1 )
    {
        RADIO_GREEN_HIGH();
    }else{
        RADIO_GREEN_LOW();
    }

    ESP_EARLY_LOGI(CONTROL_MANAGER_TAG,"Total cells paired to this control is: %d", m_totalCellsPaired);

    m_device.controlSerialNumber = 8888; //TODO: Retrieve from the device
    if ( FlashRead( m_NVM_KeyString[NVM_DEVICE_SERIAL_NUMBER], &value ) == true )
    {
        m_NvmData[NVM_DEVICE_SERIAL_NUMBER] = value;
        m_device.controlSerialNumber = m_NvmData[NVM_DEVICE_SERIAL_NUMBER];
    }
    ESP_LOGI(CONTROL_MANAGER_TAG,"Device Serial number: %d", m_device.controlSerialNumber);








#ifdef FOR_TESTING
    m_device.maximumAllowedPairedCells = REGRISTERED_CELLS_MAX;    //TODO: can be configurable.
#elif
    m_device.controlSerialNumber       = ReadControInfo(); //TODO: Implementation when the flash memory is ready
    m_device.maximumAllowedPairedCells = ReadControInfo;    //TODO: can be configurable.
    m_totalCellsPaired                 = ReadControInfo();           //TODO: Implementation when the flash memory is ready
    m_deviceControlStatus              = ReadControInfo(); //TODO: Implementation when the flash memory is ready
#endif

    m_pstruct = NULL;
    CtrlMngrUpdateCellObjects();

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

//    if ( m_pstruct != NULL){
//        ESP_LOGI(CONTROL_MANAGER_TAG,"Free the resource m_pstruct before allocating new resources.");
//        free(m_pstruct);            // Free the resources if you need to create a new cell object due to new pairing.
//    }

    if ( m_totalCellsPaired > 0){

//        m_pstruct = (CellData_t*)malloc( ( m_totalCellsPaired * sizeof( CellData_t ) ) );
//        ESP_LOGI(CONTROL_MANAGER_TAG, "Allocated %d memories for %d cell module(s).",
//                ( m_totalCellsPaired * sizeof( CellData_t ) ), m_totalCellsPaired );

        for (int x = 0; x < m_totalCellsPaired; x++){
            CtrlMngrSetCellid(x);                                //Assigning the cell id sequentially, starting from 0
        }

#ifdef FOR_TESTING
        MAC_TEST_DUMMY_CELL_DATA();
#endif

    }else{
                                                                   // do nothing and wait until the device will go to pairing mode.
    }

}

//void CtrlMngrCreateCellObject()
//{
//    m_pstruct = (CellData_t*)malloc( sizeof( CellData_t ) );
//    CtrlMngrSetCellid(0);
//}

//void CtrlMngrUpdateEachCellObject(uint8_t cellid)
//{
//    CellData_t *pstruct;
//
//    m_pstruct = (CellData_t*)realloc(m_pstruct, (cellid+1)*sizeof( CellData_t ));
//
//    if ( m_pstruct == NULL)
//    {
//        ESP_LOGE(CONTROL_MANAGER_TAG,"reallocation of memory failed.");
//    }else{
//        ESP_LOGI(CONTROL_MANAGER_TAG,"New object reallocated to cellid: %d", cellid);
//        pstruct = m_pstruct+cellid;
//        pstruct[cellid].cellid = cellid;
//    }
//}

/*
 * Function     :CtrlMngrGetCellData
 * Description  :Cell data to be sent to the BPU controller via MSP 430 radio chip
 * Parameters   :
 * Returns      :
 */
CellData_t CtrlMngrGetCellData(uint8_t cellid){
    ESP_LOGI(CONTROL_MANAGER_TAG,"Retrieving data of cellid: %d", cellid );
    ESP_LOGI(CONTROL_MANAGER_TAG,"m_CellData[%d].cellid: %d", cellid, m_CellData[cellid].cellid );
    return m_CellData[cellid];
//    return m_pstruct[cellid];
}

/*
 * Function     :CtrlMngrSetCellData
 * Description  :Cell data requested from the cell id
 * Parameters   :
 * Returns      :
 */
bool CtrlMngrSetCellData(CellData_t data){

    if ( data.cellid > m_totalCellsPaired ){
        ESP_EARLY_LOGW(CONTROL_MANAGER_TAG,"Incorrect cellid: %d",data.cellid, ESP_LOG_WARN );
        return false;
    }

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

    m_CellData[data.cellid].shuntStatus        = data.shuntStatus;
    m_CellData[data.cellid].alarmStatus        = data.alarmStatus;
    m_CellData[data.cellid].sleepStatus        = data.sleepStatus;
    m_CellData[data.cellid].cellPaired         = data.cellPaired;

    ESP_EARLY_LOGD(CONTROL_MANAGER_TAG,"Set cell ID successful", ESP_LOG_DEBUG );
    return true;
}

void CtrlMngrSetCellid(int cellid){
//    m_pstruct[cellid].cellid                  = cellid;
    m_CellData[cellid].cellid = cellid;
}

/*
 * Function     :CtrlMngrGetControlInfo
 * Description  :
 * Parameters   :
 * Returns      :
 */
ControllerDeviceInfo_t CtrlMngrGetControlInfo(){
    return m_device;
}

/*
 * Function     :CtrlMngrSetControlInfo
 * Description  :
 * Parameters   :
 * Returns      :
 */
void CtrlMngrSetControlInfo(ControllerDeviceInfo_t info){
    m_device.controlSerialNumber                 = info.controlSerialNumber;
}

/*
 * Function     :
 * Description  :
 * Parameters   :
 * Returns      :
 */
void CtrlMngrSetNumberCellsPaired(uint8_t num)
{
    m_totalCellsPaired                           = num;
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
    case CELL_CFG_BALANCE_THRESHOLD:
        m_NvmData[NVM_CELL_BALANCE_THRESHOLD] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_BALANCE_THRESHOLD], m_NvmData[NVM_CELL_BALANCE_THRESHOLD] );
        break;

    case CELL_CFG_VOLT_MIN_MAX:
        m_NvmData[NVM_CELL_VOLT_MAX] = value1;
        m_NvmData[NVM_CELL_VOLT_MIN] = value2;
        FlashWrite( m_NVM_KeyString[NVM_CELL_VOLT_MAX], m_NvmData[NVM_CELL_VOLT_MAX] );
        FlashWrite( m_NVM_KeyString[NVM_CELL_VOLT_MIN], m_NvmData[NVM_CELL_VOLT_MIN] );
        break;

    case CELL_CFG_SHUNT_MANAGE:
        //TODO
        break;

    case CELL_CFG_TEMP_MANAGE:
        //TODO
        break;

    case CELL_CFG_HIGH_RESISTANCE:
        m_NvmData[NVM_CELL_HIGH_RESISTANCE] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_HIGH_RESISTANCE], m_NvmData[NVM_CELL_HIGH_RESISTANCE] );
        break;

    case CELL_CFG_VOLT_HYST:
        m_NvmData[NVM_CELL_VOLT_HYST] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_VOLT_HYST], m_NvmData[NVM_CELL_VOLT_HYST] );
        break;

    case CELL_CFG_NTC_HYST:
        m_NvmData[NVM_CELL_RESISTANCE_HYST] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_RESISTANCE_HYST], m_NvmData[NVM_CELL_RESISTANCE_HYST] );
        break;

    case CELL_CFG_SLEEP_VOLTAGE_THRESH:
        m_NvmData[NVM_CELL_SLEEP_VOLTAGE_THRESH] = value1;
        FlashWrite( m_NVM_KeyString[NVM_CELL_SLEEP_VOLTAGE_THRESH], m_NvmData[NVM_CELL_SLEEP_VOLTAGE_THRESH] );
        break;

    case BMS_CTRL_CFG_LINK_IDLE:
        //TODO
        break;
    default:
        ESP_EARLY_LOGW(CONTROL_MANAGER_TAG, "Invalid config type, %d ",type, ESP_LOG_WARN );
        return false;
    break;
    }

    ESP_EARLY_LOGI(CONTROL_MANAGER_TAG,"Device configuration update done", ESP_LOG_INFO );
    return true;

}

void CtrlMngrSetTotalPairedCells(int32_t value)
{
    m_NvmData[NVM_TOTAL_CELLSPAIRED] = value;
    FlashWrite( m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED],m_NvmData[NVM_TOTAL_CELLSPAIRED] );
}

void CtrlMngrLoop()
{
    ProcessCommandGetCellUpdate();
    PairingProcessOp();
    BpuPairingProcessOp();
}




