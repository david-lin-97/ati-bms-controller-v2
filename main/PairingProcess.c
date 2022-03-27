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




/*
 * Function     : PairingInit
 * Description  : PairingInit
 * Parameters   :
 * Returns      :
 */
void PairingInit(){
    esp_log_level_set(PAIRING_PROCESS_TAG, ESP_LOG_NONE);
//    ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing Initialise", ESP_LOG_INFO);
    SetPairingStatus( PAIRING_DISABLE );
    //TODO: Set the PAIR_ACK to LOW

}


/*
 * Function     : PairingProcess
 * Description  : PairingProcess
 * Parameters   :
 * Returns      :
 */
void PairingProcessOp(){

    int32_t value;

    if ( GetPairingStatus() == PAIRING_STARTED || GetPairingStatus() == PAIRING_WAITING_REQUEST || GetPairingStatus() == PAIRING_REQUESTED  )
    {
        RADIO_GREEN_TOGGLE();
    }

    switch ( GetPairingStatus() )
    {

    case PAIRING_DISABLE:
        //Do nothing....
        break;

    case PAIRING_STARTED:
    {

        ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing started", ESP_LOG_INFO);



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
            ESP_EARLY_LOGW(PAIRING_PROCESS_TAG, "Pairing waiting req timeout. Retry...", ESP_LOG_WARN);
            ESP_EARLY_LOGW(PAIRING_PROCESS_TAG, "No more cells requesting for pairing request", ESP_LOG_WARN);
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

        ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing requested.", ESP_LOG_INFO);
        m_pairingReqTimer = 0;                                                   // TODO: Needs to implement metaphor
        break;

    case PAIRING_CELLMODULES_COMPLETED:
        value = 0;
        value = CtrlMngrGetNumberCellsPaired();

        ESP_EARLY_LOGI(PAIRING_PROCESS_TAG, "Pairing completed. Paired cells: %d", value, ESP_LOG_INFO);

        if (!FlashWrite( m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED], value ))
        {
            SetPairingStatus(PAIRING_DISABLE);
            RADIO_GREEN_LOW();
        }
        else
        {
            CtrlMngrUpdateCellObjects();
            SetPairingStatus(PAIRING_ACCEPT_BROADCAST_REQ);

//            vTaskDelay(1000/portTICK_PERIOD_MS);
        }

//        esp_restart();  //TODO: Can we just restart the esp rather than just allocating a set of memory.

        break;

    case PAIRING_ACCEPT_BROADCAST_REQ:
        // Wait until all broadcast request has been completed
        // See ProcessCommand.c file for the implementation of the BPR command
        RADIO_GREEN_TOGGLE();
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

