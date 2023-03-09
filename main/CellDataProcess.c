/*
 * GetCellDataProcessLoop.c
 *
 *  Created on: 31 Mar 2022
 *      Author: Marc.Lozarita
 */

#include <stdio.h>
#include "CellDataProcess.h"

#define CELL_DATA_WAITING_TIMEOUT                50

DefGetCellDataStates_e m_GetCellDataStatus;
uint8_t m_CellIdCounter;
uint8_t m_WaitingCounter;
uint8_t m_CellDataRequestTimer;
static bool m_OneCellModulePutToSleep;

static const char *GET_CELLDATA_PROCESS_TAG = "GET_CELLDATA_PROCESS";


static void updateCellData(int cellid){
    CellData_t *cellData;
    cellData = CtrlMngrGetCellData2(cellid);
    cellData->status = false;
    cellData->volt = 0;
    cellData->bpuStatus = BPU_STATE_UNKNOWN;
    cellData->cellShuntStatus = false;
    cellData->cellSleepStatus = false;
    cellData->NtcResistanceEXT = 0;
    cellData->ntcRes = 0;
    cellData->cellAlarmStatus = true;
    cellData->resistance = 0;
}

/*
 * Function     : GetCellDataProcessInit
 * Description  :
 * Parameters   :
 * Returns      :
 */
void CellDataProcessInit()
{
    esp_log_level_set(GET_CELLDATA_PROCESS_TAG, ESP_LOG_INFO);
    ESP_LOGI(GET_CELLDATA_PROCESS_TAG, "CellDataProcess Initialise");
    m_GetCellDataStatus = GETCELLDATA_UPD;
    m_CellIdCounter = 1; // points to first cell id.
    m_WaitingCounter = 0;
    m_OneCellModulePutToSleep = false;
}

/*
 * Function     : GetCellDataProcessLoop
 * Description  :
 * Parameters   :
 * Returns      :
 */
void CellDataProcessLoop()
{
    // if one cell module requested for a sleep, then pull all cell modules to sleep.
    if (m_OneCellModulePutToSleep == true){
        SetCellModulesToSleep();
        m_OneCellModulePutToSleep= false;
    }

    switch(m_GetCellDataStatus)
    {
    case GETCELLDATA_SUSPENDED:
        ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Acquiring cell data suspended. ");
        m_CellIdCounter = 1;
        m_WaitingCounter = 0;
        break;

    case GETCELLDATA_UPD:

        if ( CtrlMngrGetNumberCellsPaired() == 0)
        {
            ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "No cells paired to this controller!!!");
            return;
        }

        m_CellDataRequestTimer = 0;

        if ( !ProcessCommandGetCellUpdate(m_CellIdCounter) )
        {
            ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "Failed to send the upd command to cell id: %d",m_CellIdCounter );
            // Do not re-send the upd command, instead just proceed to the next cell modules.

            //Check if the cell id counter is in the last paired cells and reset the counter back to 1.
            if ( m_CellIdCounter == CtrlMngrGetNumberCellsPaired() )
            {
                m_CellIdCounter = 1;
            }
        }
        else
        {
            // Change status to waiting
            m_GetCellDataStatus = GETCELLDATA_WAITING_REQUEST;
        }
        break;

    case GETCELLDATA_WAITING_REQUEST:
        ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Waiting for cell data of cell id: %d ",m_CellIdCounter);
        if ( m_CellDataRequestTimer > CELL_DATA_WAITING_TIMEOUT )
        {
            ++CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr;

            ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "Timed-out. rpd not received for cell id %d, with failed counter: %d",
                    m_CellIdCounter,
                    CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr);

            if (CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr > MAX_FAILURE_COUNT){
                updateCellData(m_CellIdCounter);
            }


            // rpd command not received. just proceed to the next cell module.
            if ( m_CellIdCounter < CtrlMngrGetNumberCellsPaired() )
            {
                // Set to continue requesting cell data
                m_CellIdCounter++;
                m_GetCellDataStatus = GETCELLDATA_UPD;
            }else
            {
                // Received the last cell data. State transition to analyse the cell data.
                m_GetCellDataStatus = GETCELLDATA_ANALYSED_ALL;
            }

            break;
        }
        m_CellDataRequestTimer++;
        break;

    case GETCELLDATA_RECEIVED:
        ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Received data of cell id: %d ",m_CellIdCounter);

        // Resets the failure counter when control module receives data from the cell module being requested.
        CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr = 0;

        if ( m_CellIdCounter < CtrlMngrGetNumberCellsPaired() )
        {
            // Set to continue requesting cell data
            m_CellIdCounter++;
            m_GetCellDataStatus = GETCELLDATA_UPD;
        }else
        {
            // Received the last cell data. State transition to analyse the cell data.
            m_GetCellDataStatus = GETCELLDATA_ANALYSED_ALL;
        }

        break;

    case GETCELLDATA_ANALYSED_ALL:
    {
        ESP_LOGI(GET_CELLDATA_PROCESS_TAG, "Analysing all cell data gathered....");
        // Check the cell data
        CtrlMngrAnalysedCellMod();
        m_CellIdCounter = 1; // reset back to cell id 1
        m_GetCellDataStatus = GETCELLDATA_UPD;
        break;
    }
    default:
        ESP_LOGE(GET_CELLDATA_PROCESS_TAG, "Invalid GETCELLDATA STATES. Try retrieving from cell id 1 again.");
        m_CellIdCounter = 1; // reset back to cell id 1
        m_GetCellDataStatus = GETCELLDATA_UPD;
        break;
    }
}

void SetCellDataProcessStatus(DefGetCellDataStates_e state)
{
    m_GetCellDataStatus = state;
}

DefGetCellDataStates_e GetCellDataProcessStatus()
{
    return m_GetCellDataStatus;
}


void SetOneCellModuleToSleep(bool value)
{
    m_OneCellModulePutToSleep = value;
}
