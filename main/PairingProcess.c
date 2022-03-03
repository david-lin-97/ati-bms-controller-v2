/*
 * PairingProcess.c
 *
 *  Created on: 10 Mar 2022
 *      Author: Marc.Lozarita
 */

#include "esp_log.h"

#include "PairingProcess.h"

#define PAIRING_REQ_TIMEOUT                      10000 //msec
#define PAIRING_MAX_RETRY                        3



static const char *PAIRING_PROCESS_TAG = "PAIRING PROCESS";

static DefPairingStates_e m_PairingStatus;
uint32_t m_pairingReqTimer;
uint8_t m_pairingRetries;




/*
 * Function     : PairingInit
 * Description  : PairingInit
 * Parameters   :
 * Returns      :
 */
void PairingInit(){
    ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing Initialise", ESP_LOG_INFO);
    SetPairingStatus( PAIRING_DISABLE );
    m_pairingReqTimer = 0;
    m_pairingRetries =  0;
    //TODO: Set the PAIR_ACK to LOW

}


/*
 * Function     : PairingProcess
 * Description  : PairingProcess
 * Parameters   :
 * Returns      :
 */
void PairingProcessOp(){

    switch ( GetPairingStatus() )
    {

    case PAIRING_DISABLE:
        //Do nothing....
        break;

    case PAIRING_STARTED:
    {

        ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing started", ESP_LOG_INFO);

        //TODO: SET PAIR_ACK to HIGH then set it back to LOW
        SetPairingStatus(PAIRING_WAITING_REQUEST);
        m_pairingReqTimer = 0;
        m_pairingRetries  = 0;
        break;
    }

    case PAIRING_WAITING_REQUEST:
        //Set timer for how long should we wait.....
        if ( m_pairingReqTimer > PAIRING_REQ_TIMEOUT )
        {
            ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing waiting req timeout. Retry...", ESP_LOG_WARN);
            m_pairingRetries++;
            SetPairingStatus(PAIRING_STARTED);

        }else if (m_pairingRetries > PAIRING_MAX_RETRY){
            ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing retries over the limit", ESP_LOG_WARN);
            //stop the pairing process
            SetPairingStatus(PAIRING_DISABLE);
            //TODO: Set an LED indicator to inform user...????

        }else{
            //TODO: Set an LED indicator that we are waiting....
            //keep waiting
        }

        m_pairingReqTimer++;
        break;

    case PAIRING_REQUESTED:
        ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing requested.", ESP_LOG_WARN);
        break;

    case PAIRING_COMPLETED:

        ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing completed", ESP_LOG_WARN);

        //TODO: Store the number of cell in the flash memory
        CtrlMngrUpdateCellObjects();             // Create a new cell objects based on the new paired cells.
        SetPairingStatus(PAIRING_DISABLE);


        break;
    default:
        SetPairingStatus(PAIRING_DISABLE);
        //TODO: Set the number of cell as default from the stored flash memory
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

