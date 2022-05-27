/*
 * PairingProcess.c
 *
 *  Created on: 10 Mar 2022
 *      Author: Marc.Lozarita
 */

#include "esp_log.h"
#include "PairingProcess.h"

#define PAIRING_REQ_TIMEOUT                      20 //sec



static const char *PAIRING_PROCESS_TAG = "PAIRING PROCESS";

static DefPairingStates_e m_PairingStatus;
uint32_t m_pairingReqTimer;
static uint8_t m_CellPairingReqCntr;




/*
 * Function     : PairingInit
 * Description  : PairingInit
 * Parameters   :
 * Returns      :
 */
void PairingInit(){
    esp_log_level_set(PAIRING_PROCESS_TAG, ESP_LOG_DEBUG);
    ESP_LOGI(PAIRING_PROCESS_TAG, "Pairing Initialise");
    m_PairingStatus = PAIRING_DISABLE;
    //TODO: Set the PAIR_ACK to LOW
    m_CellPairingReqCntr     = 0;

}


/*
 * Function     : PairingProcess
 * Description  : PairingProcess
 * Parameters   :
 * Returns      :
 */
void PairingProcessOp(){


    CellData_t cellDataInfo;

    if ( GetPairingStatus() == PAIRING_STARTED || GetPairingStatus() == PAIRING_WAITING_REQUEST || GetPairingStatus() == PAIRING_REQUESTED  )
    {
    }

    switch ( GetPairingStatus() )
    {

    case PAIRING_DISABLE:
        //Do nothing....
        m_CellPairingReqCntr = 0;
        break;

    case PAIRING_STARTED:
    {
        ESP_LOGI(PAIRING_PROCESS_TAG, "Cell Pairing started");

        CtrlMngrSetNumberCellsPaired(0);  //reset the m_totalCellsPaired to 0.
        // Send signal to the cell module
        PAIR_ACK_SIGNAL();
        // Set the pairing state
        m_PairingStatus = PAIRING_WAITING_REQUEST;
        m_pairingReqTimer = 0;

        break;
    }

    case PAIRING_WAITING_REQUEST:

        ESP_LOGI(PAIRING_PROCESS_TAG, "Waiting for Pairing Req, timer: %d", m_pairingReqTimer);
        //Set timer for how long should we wait.....


        if ( m_pairingReqTimer >= PAIRING_REQ_TIMEOUT )
        {
            ESP_LOGW(PAIRING_PROCESS_TAG, "Cell module pairing request timed-out. No cells / No more cells requesting for pairing request. Exit Cell pairing.");

            // Assume that their are no cell modules requesting.
            m_PairingStatus = PAIRING_CELLMODULES_COMPLETED;
            break;
        }
        else
        {
            //keep waiting for the prq
        }

        m_pairingReqTimer++;
        break;

    case PAIRING_REQUESTED:

        m_CellPairingReqCntr++;

        ESP_LOGI(PAIRING_PROCESS_TAG, "New paired cell module. m_CellPairingReqCntr: %d",m_CellPairingReqCntr);

        //Set the new cell id.
        CtrlMngrSetCellid(m_CellPairingReqCntr);
        cellDataInfo = CtrlMngrGetCellData(m_CellPairingReqCntr);
        cellDataInfo.cellPaired = true;
        cellDataInfo.bpuPaired = false; // force this to false and it will be set in the bpu pairing process

        CtrlMngrSetCellPairStatus(cellDataInfo);

        // Send pairing response with cell id to the requesting cell module
        SendPairingResp(m_CellPairingReqCntr);

        // Set total number of paired cells
        CtrlMngrSetNumberCellsPaired(m_CellPairingReqCntr);

        // Set back the pairing state to pairing request for another module.
        m_PairingStatus = PAIRING_WAITING_REQUEST;

        m_pairingReqTimer = 0;
        break;

    case PAIRING_CELLMODULES_COMPLETED:

        ESP_LOGI( PAIRING_PROCESS_TAG, "Pairing completed. Paired cells: %d", m_CellPairingReqCntr );

        if (!FlashWrite( m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED], m_CellPairingReqCntr ))
        {
            m_PairingStatus = PAIRING_DISABLE;
        }
        else
        {
            m_PairingStatus = PAIRING_COMPLETED;
        }
//        esp_restart();

        break;

    case PAIRING_COMPLETED:

        CtrlMngrSetNumberCellsPaired(m_CellPairingReqCntr);
        m_PairingStatus = PAIRING_DISABLE;
        SetCellDataProcessStatus(GETCELLDATA_UPD); // Start the process of sending upd commands to each cell modules
        break;
    default:
        m_PairingStatus = PAIRING_DISABLE;
        //TODO: Set a warning LED indicator to flash to the user
        break;
    }
}

/*
 * Function     : GetPairingStatus
 * Description  : GetPairingStatus
 * Parameters   :
 * Returns      :
 */
DefPairingStates_e GetPairingStatus(){
    return m_PairingStatus;
}

/*
 * Function     : SetPairingStatus
 * Description  : SetPairingStatus
 * Parameters   :
 * Returns      :
 */
void SetPairingStatus(DefPairingStates_e pairstatus){
    m_PairingStatus = pairstatus;
}

void PairingProcessCompleted(){

    //TODO: Store the number of paired cells to the flash memory.
}

