/*
 * GetCellDataProcessLoop.c
 *
 *  Created on: 31 Mar 2022
 *      Author: Marc.Lozarita
 */

#include <stdio.h>
#include "CellDataProcess.h"

#define CELL_DATA_WAITING_TIMEOUT                5

DefGetCellDataStates_e m_GetCellDataStatus;
uint8_t m_CellIdCounter;
uint8_t m_WaitingCounter;
uint8_t m_CellDataRequestTimer;

static const char *GET_CELLDATA_PROCESS_TAG = "GET_CELLDATA_PROCESS";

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
    m_CellIdCounter = 0;
    m_WaitingCounter = 0;
}

/*
 * Function     : GetCellDataProcessLoop
 * Description  :
 * Parameters   :
 * Returns      :
 */
void CellDataProcessLoop()
{
    if ( CtrlMngrGetNumberCellsPaired() == 0)
    {
        ESP_LOGE(GET_CELLDATA_PROCESS_TAG, "No cells paired to this controller!!!");
        return;
    }

    switch(m_GetCellDataStatus)
    {
    case GETCELLDATA_SUSPENDED:
        ESP_LOGI(GET_CELLDATA_PROCESS_TAG, "Acquiring cell data suspended. ");
        m_CellIdCounter = 0;
        m_WaitingCounter = 0;
        break;

    case GETCELLDATA_UPD:
        m_CellIdCounter++;
        m_CellDataRequestTimer = 0;
        ESP_LOGI(GET_CELLDATA_PROCESS_TAG, "Sending upd command to cell id: %d ",m_CellIdCounter);

        if ( !ProcessCommandGetCellUpdate(m_CellIdCounter) )
        {
            ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "Failed to send the upd command to cell id: %d",m_CellIdCounter );
            // Do not re-send the upd command, instead just proceed to the next cell modules.
            if ( m_CellIdCounter == CtrlMngrGetNumberCellsPaired() )
            {
                m_CellIdCounter = 0;
            }

        }else{
            // Change status to waiting
            m_GetCellDataStatus = GETCELLDATA_WAITING_REQUEST;
        }
        break;

    case GETCELLDATA_WAITING_REQUEST:
        ESP_LOGI(GET_CELLDATA_PROCESS_TAG, "Waiting for cell data of cell id: %d ",m_CellIdCounter);
        if ( m_CellDataRequestTimer > CELL_DATA_WAITING_TIMEOUT )
        {
            ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "Time-out. rpd not received for cell id %d",m_CellIdCounter);
            // rpd command not received. just procedd to the next cell module.
            if ( m_CellIdCounter < CtrlMngrGetNumberCellsPaired() )
            {
                m_CellIdCounter++;
            }else{
                m_CellIdCounter = 0;
            }
            m_GetCellDataStatus = GETCELLDATA_UPD;
            break;
        }
        m_CellDataRequestTimer++;
        break;

    case GETCELLDATA_RECEIVED:
        ESP_LOGI(GET_CELLDATA_PROCESS_TAG, "Received data of cell id: %d ",m_CellIdCounter);
        ESP_GREEN_TOGGLE();

        if ( m_CellIdCounter < CtrlMngrGetNumberCellsPaired() )
        {
            m_CellIdCounter++;
        }else{
            m_CellIdCounter = 0; // reset back from the beginning.
        }

        //TODO. Transfer here the saving of the cell data from the processcommand
        m_GetCellDataStatus = GETCELLDATA_UPD;
        break;
    default:
        m_GetCellDataStatus = GETCELLDATA_UPD;
        break;
    }
}

void SetCellDataProcessStatus(DefGetCellDataStates_e state)
{
    m_GetCellDataStatus = state;
}
