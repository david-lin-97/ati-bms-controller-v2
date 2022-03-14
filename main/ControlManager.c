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
static uint32_t m_totalCellsPaired;              // The total number or paired cells in the bms control module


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

        ESP_EARLY_LOGI(CONTROL_MANAGER_TAG,"Setting the Dummy data, iteration %d",x);

        CtrlMngrSetCellData(dummydata);
    }
}
#endif


/*
 * Function     :CtrlMngrInit
 * Description  :Initialise the control manager file
 * Parameters   :
 * Returns      :
 */
void CtrlMngrInit(){
    ESP_EARLY_LOGI(CONTROL_MANAGER_TAG,"Start of CtrlMngrInit");
    int32_t value;

    value = 0;

    GpioInit();

    FlashInit();

    ProcessCommandInit();
    PairingInit();

    m_totalCellsPaired = REGISTERED_DEFAULT_CELLS;

    // Retrieve the number of cell module paired in this control module
    if ( FlashRead("TtlCellPaired", &value) == true )
    {
        m_totalCellsPaired = value;
    }

    ESP_EARLY_LOGI(CONTROL_MANAGER_TAG,"Total cells paired to this control is: %d", m_totalCellsPaired);


#ifdef FOR_TESTING
    m_device.controlSerialNumber = 12345;                                  //TODO: retrieve serial number from the flash memory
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

    if ( m_pstruct != NULL){
        free(m_pstruct);            // Free the resources if you need to create a new cell object due to new pairing.
    }

    if ( m_totalCellsPaired > 0){

        m_pstruct = (CellData_t*)malloc( ( m_totalCellsPaired * sizeof( CellData_t ) ) ); //TODO: Free the allocated memory!!! OR no need to free the allocated memory!
        ESP_EARLY_LOGI(CONTROL_MANAGER_TAG, "Allocated %d of memory for the number of cell modules.", m_totalCellsPaired);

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

/*
 * Function     :CtrlMngrGetCellData
 * Description  :Cell data to be sent to the BPU controller via MSP 430 radio chip
 * Parameters   :
 * Returns      :
 */
CellData_t CtrlMngrGetCellData(uint8_t cellid){
    return m_pstruct[cellid];
}

/*
 * Function     :CtrlMngrSetCellData
 * Description  :Cell data requested from the cell id
 * Parameters   :
 * Returns      :
 */
bool CtrlMngrSetCellData(CellData_t data){

    if ( data.cellid > m_totalCellsPaired ){
        ESP_EARLY_LOGI(CONTROL_MANAGER_TAG,"Incorrect cellid: %d",data.cellid, ESP_LOG_WARN );
        return false;
    }

    m_pstruct[data.cellid].volt               = data.volt;
    m_pstruct[data.cellid].ntcRes             = data.ntcRes;
    m_pstruct[data.cellid].ntcRes_B           = data.ntcRes_B;
    m_pstruct[data.cellid].resistance         = data.resistance;
    m_pstruct[data.cellid].NtcResistanceEXT   = data.NtcResistanceEXT;
    m_pstruct[data.cellid].NtcResistanceEXT_B = data.NtcResistanceEXT_B;
    if ( data.cellid == 0 ){
        m_pstruct[data.cellid].current            = data.current;           // Current value will only be appended at the first cell module.
    }else{
        m_pstruct[data.cellid].current            = 0;
    }

    m_pstruct[data.cellid].shuntStatus        = data.shuntStatus;
    m_pstruct[data.cellid].alarmStatus        = data.alarmStatus;

    ESP_EARLY_LOGI(CONTROL_MANAGER_TAG,"Set cell ID successful", ESP_LOG_DEBUG );
    return true;
}

void CtrlMngrSetCellid(int cellid){
    m_pstruct[cellid].cellid                  = cellid;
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


void CtrlMngrSetNumberCellsPaired(uint8_t num)
{
    m_totalCellsPaired                           = num;
}

uint8_t CtrlMngrGetNumberCellsPaired(){
    return m_totalCellsPaired;
}

void CtrlMngrLoop()
{
    PairingProcessOp();
}




