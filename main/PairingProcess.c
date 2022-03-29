/*
 * PairingProcess.c
 *
 *  Created on: 10 Mar 2022
 *      Author: Marc.Lozarita
 */

#include "esp_log.h"

#include "PairingProcess.h"

#define PAIRING_REQ_TIMEOUT                      10 //sec



static const char *PAIRING_PROCESS_TAG = "PAIRING PROCESS";

static DefPairingStates_e m_PairingStatus;
uint32_t m_pairingReqTimer;
static uint8_t m_BeforeTotalPairedCells;
static uint8_t m_CellPairingReqCntr;




/*
 * Function     : PairingInit
 * Description  : PairingInit
 * Parameters   :
 * Returns      :
 */
void PairingInit(){
    esp_log_level_set(PAIRING_PROCESS_TAG, ESP_LOG_INFO);
    ESP_LOGI(PAIRING_PROCESS_TAG, "Pairing Initialise");
    SetPairingStatus( PAIRING_DISABLE );
    //TODO: Set the PAIR_ACK to LOW
    m_BeforeTotalPairedCells = 0;
    m_CellPairingReqCntr     = 0;

}


/*
 * Function     : PairingProcess
 * Description  : PairingProcess
 * Parameters   :
 * Returns      :
 */
void PairingProcessOp(){

    int32_t value;

    CellData_t cellDataInfo;

    if ( GetPairingStatus() == PAIRING_STARTED || GetPairingStatus() == PAIRING_WAITING_REQUEST || GetPairingStatus() == PAIRING_REQUESTED  )
    {
        RADIO_GREEN_TOGGLE();
    }

    switch ( GetPairingStatus() )
    {

    case PAIRING_DISABLE:
        //Do nothing....
        m_CellPairingReqCntr = 0;
        m_BeforeTotalPairedCells = 0; // Ensure that this is always 0 before starting the pairing.
        break;

    case PAIRING_STARTED:
    {
        ESP_LOGI(PAIRING_PROCESS_TAG, "Pairing started");

        // Save the previous total paired cells before setting the counter to 0.
        m_BeforeTotalPairedCells = CtrlMngrGetNumberCellsPaired();

//        CtrlMngrSetNumberCellsPaired(0);  //reset the m_totalCellsPaired to 0.

        PAIR_ACK_SIGNAL();
        vTaskDelay(10/portTICK_PERIOD_MS);

        SetPairingStatus(PAIRING_WAITING_REQUEST);
        m_pairingReqTimer = 0;

        break;
    }

    case PAIRING_WAITING_REQUEST:

        ESP_EARLY_LOGD(PAIRING_PROCESS_TAG, "Waiting for Pairing Req, timer: %d", m_pairingReqTimer, ESP_LOG_DEBUG);
        //Set timer for how long should we wait.....


        if ( m_pairingReqTimer > PAIRING_REQ_TIMEOUT )
        {
            ESP_LOGW(PAIRING_PROCESS_TAG, "Pairing waiting req timeout. Retry...");
            ESP_LOGW(PAIRING_PROCESS_TAG, "No more cells requesting for pairing request");
            //stop the pairing process
            SetPairingStatus(PAIRING_CELLMODULES_COMPLETED);
            break;
        }
        else
        {
            //TODO: Set an LED indicator that we are waiting....
            //keep waiting
        }

        m_pairingReqTimer++;
        break;

    case PAIRING_REQUESTED:

        ESP_LOGI(PAIRING_PROCESS_TAG, "Pairing requested.");
        m_CellPairingReqCntr = m_CellPairingReqCntr + 1;

        if ( m_CellPairingReqCntr < m_BeforeTotalPairedCells )
        {
            // No need to reallocate memory because the cell is already existing.
            ESP_LOGI(PAIRING_PROCESS_TAG, "Existing cell. No need to create a new object");

            cellDataInfo = CtrlMngrGetCellData(m_CellPairingReqCntr - 1);
            cellDataInfo.cellPaired = true;
        }
        else
        {   // New paired cell module.
            ESP_LOGI(PAIRING_PROCESS_TAG, "New paired cell module. m_CellPairingReqCntr: %d",m_CellPairingReqCntr);
            CtrlMngrSetCellid(m_CellPairingReqCntr-1);
            cellDataInfo = CtrlMngrGetCellData(m_CellPairingReqCntr-1);
            cellDataInfo.cellPaired = true;
        }

        SendPairingResp(cellDataInfo.cellid);

        m_PairingStatus = PAIRING_WAITING_REQUEST;




        m_pairingReqTimer = 0;                                                   // TODO: Needs to implement metaphor
        break;

    case PAIRING_CELLMODULES_COMPLETED:

        ESP_LOGI( PAIRING_PROCESS_TAG, "Pairing completed. Paired cells: %d", m_CellPairingReqCntr );

        if (!FlashWrite( m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED], m_CellPairingReqCntr ))
        {
            SetPairingStatus(PAIRING_DISABLE);
            RADIO_GREEN_LOW();
        }
        else
        {
            SetPairingStatus(PAIRING_COMPLETED);

//            vTaskDelay(1000/portTICK_PERIOD_MS);
        }

//        esp_restart();  //TODO: Can we just restart the esp rather than just allocating a set of memory.

        break;

    case PAIRING_COMPLETED:
        RADIO_GREEN_HIGH();
        SetPairingStatus(PAIRING_DISABLE);
        break;
    default:
        SetPairingStatus(PAIRING_DISABLE);
        //TODO: Set the number of cell as default from the stored flash memory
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

