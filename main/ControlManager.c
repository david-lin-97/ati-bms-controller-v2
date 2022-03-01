/*
 * ControlManager.c
 *
 *  Created on: 2 Mar 2022
 *      Author: Marc.Lozarita
 */


#include <stdio.h>

#include "esp_log.h"

#include "ControlManager.h"
#include "CellObject.h"

#define REGISTERED_CELL_MOD_MAX                            60


ControllerDeviceInfo_t m_device;
cellData_t *m_pstruct;

static const char *CONTROL_MANAGER_TAG = "CONTROL_MANAGER";

void CtrlMngrInit(){
    //TODO: Initialize variables
    m_device.controlSerialNumber = 12345; //TODO: retrieve serial number from the flash memory
    m_device.numberOfPairedCells = 5; //TODO: retrieve the number of cells registered in the flash memory.
    m_pstruct = NULL;

    if ( m_device.numberOfPairedCells > 0){

        m_pstruct = (cellData_t*) malloc(m_device.numberOfPairedCells*sizeof(m_pstruct));
        ESP_EARLY_LOGI(CONTROL_MANAGER_TAG, "Allocated %d of memory for the number of cell modules.", m_device.numberOfPairedCells);
        ESP_EARLY_LOGI(CONTROL_MANAGER_TAG, "The size of the allocated memory is: %d.", sizeof(m_pstruct));
    }else{
        // do nothing and wait until the device will go to pairing mode.
    }
}

void CtrlMngrCreateObjects(uint8_t num){

    if (m_pstruct == NULL){

    }
}

/*
 * Function     :CtrlMngrGetCellData
 * Description  :Cell data to be sent to the BPU controller via MSP 430 radio chip
 * Parameters   :
 * Returns      :
 */
cellData_t CtrlMngrGetCellData(uint8_t cellid){
    return m_pstruct[cellid];
}

/*
 * Function     :CtrlMngrSetCellData
 * Description  :Cell data retrieved from the cell id
 * Parameters   :
 * Returns      :
 */
bool CtrlMngrSetCellData(int cellid, cellData_t data){

    if ( cellid != data.cellid ){
        ESP_EARLY_LOGI(CONTROL_MANAGER_TAG, "Incorrect Cell IDs",ESP_LOG_ERROR);
        return false;
    }

    m_pstruct[cellid].cellid           = data.cellid;
    m_pstruct[cellid].volt             = data.volt;
    m_pstruct[cellid].ntcRes           = data.ntcRes;
    m_pstruct[cellid].resistance       = data.resistance;
    m_pstruct[cellid].NtcResistanceEXT = data.NtcResistanceEXT;
    m_pstruct[cellid].shuntStatus      = data.shuntStatus;
    m_pstruct[cellid].alarmStatus      = data.alarmStatus;

    return true;
}

ControllerDeviceInfo_t CtrlMngrGetControlInfo(){
    return m_device;

}
void CtrlMngrSetControlInfo(ControllerDeviceInfo_t info){
    m_device.controlSerialNumber = info.controlSerialNumber;
    m_device.numberOfPairedCells = info.numberOfPairedCells;
}

