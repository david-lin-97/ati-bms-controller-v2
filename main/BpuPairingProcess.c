/*
 * BpuPairingProcess.c
 *
 *  Created on: 28 Mar 2022
 *      Author: Marc.Lozarita
 */

#include "BpuPairingProcess.h"

#define BPU_BROADCAST_PAIR_REQ_TIMEOUT           500

static const char *BPU_PAIRING_PROCESS_TAG = "BPU PAIRING PROCESS";
Def_Bpu_PairingStates_e m_BpuPairingState;
static uint8_t m_BpuBroadcastPairedCntr;
static uint16_t m_BpuBroadcastPairReqTimeout;
static bool m_RadioPairedFlag = false;

/*
 * Function     : BpuPairingProcessInit
 * Description  :
 * Parameters   :
 * Returns      :
 */
void BpuPairingProcessInit()
{
    esp_log_level_set(BPU_PAIRING_PROCESS_TAG, ESP_LOG_INFO);
    m_BpuPairingState = BPU_PAIRING_DISABLE;

    m_BpuBroadcastPairedCntr = 0;
    m_BpuBroadcastPairReqTimeout = BPU_BROADCAST_PAIR_REQ_TIMEOUT;
}


/*
 * Function     : BpuPairingProcessOp
 * Description  : State Machine of the Broadcast pairing process
 * Parameters   :
 * Returns      :
 */
void BpuPairingProcessOp()
{
    //cell_data_t *cellData;
    int numCells;

    switch(m_BpuPairingState)
    {
        case BPU_PAIRING_DISABLE:
        {
            // Do nothing for now.
            m_BpuBroadcastPairedCntr = 0;
            m_BpuBroadcastPairReqTimeout = BPU_BROADCAST_PAIR_REQ_TIMEOUT;
            return;
        }
        case BPU_PAIRING_STARTED:
        {
            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "BPU Pairing started");
            //BPU Pairing started when PST command is received.
            m_RadioPairedFlag = false;

            vTaskDelay(1000/portTICK_PERIOD_MS);

            //Check if there is any cells paired already during the cell module pairing process
            if ( get_pairing_status() == PAIRING_DISABLE && CtrlMngrGetNumberCellsPaired() > 0 )
            {
                m_BpuBroadcastPairReqTimeout = BPU_BROADCAST_PAIR_REQ_TIMEOUT;
                m_BpuPairingState = BPU_PAIRING_WAITING_BROADCAST_REQUEST;
            }

            // Counter if prq not received by the control module from the cell module.
            if (!m_BpuBroadcastPairReqTimeout--) {
                ESP_LOGE(BPU_PAIRING_PROCESS_TAG, "No pairing request (PRQ) received from the cell modules. Exit BPU pairing process.");
                m_BpuPairingState = BPU_PAIRING_COMPLETED;
            }

            break;
        }
        //Waiting for the BPR command from the MSP chip
        case BPU_PAIRING_WAITING_BROADCAST_REQUEST:
        {

            ESP_LOGD(BPU_PAIRING_PROCESS_TAG, "Waiting for Broadcast Pairing Request");

            if (!m_BpuBroadcastPairReqTimeout--) {
                ESP_LOGW(BPU_PAIRING_PROCESS_TAG, "Broadcast Pairing Request (BPR) timed-out. Exit BPU pairing process.");
                m_BpuPairingState = BPU_PAIRING_COMPLETED;
            }
            break;
        }
        // BPR command received from the MSP chip.
        // BPU_PAIRING_BROADCAST_REQUEST_RECEIVED will be set from the process command
        case BPU_PAIRING_BROADCAST_REQUEST_RECEIVED:
        {
            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Broadcast Pairing Request received.");


            // Check if there is no paired cell module, exit bpu pairing process.
            if (CtrlMngrGetNumberCellsPaired() == 0)
            {
                ESP_LOGE(BPU_PAIRING_PROCESS_TAG, "No cell modules paired in this controller. Exit BPU pairing process");
                m_BpuPairingState = BPU_PAIRING_COMPLETED;
                break;
            }

            // Loop and check which cell id has not been paired with the bpu.
//            for (int x = 1; x <= CtrlMngrGetNumberCellsPaired(); x++)
//            {
                numCells = CtrlMngrGetNumberCellsPaired();
                ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "num cells -> %d, bpuPaired -> %d",numCells, m_RadioPairedFlag);

                if ( m_RadioPairedFlag == false )
                {
                    // Send brp <cell id> back to the msp430 chip
                    SendBroadCastPairResp( numCells);
//                    SendBroadCastPairResp( numCells,  CtrlMngrGetFirmwareVer());
                    m_BpuBroadcastPairedCntr++;
                    // Tag it that the cellid in process has been paired.
//                    cellData->bpu_paired = true;
//                    CtrlMngrSetCellPairStatus(cellData);
                    m_RadioPairedFlag = true;
                    m_BpuBroadcastPairReqTimeout = BPU_BROADCAST_PAIR_REQ_TIMEOUT;
                    m_BpuPairingState = BPU_PAIRING_BROADCAST_WAITING_PAIRING_PAIRED;
                    return;
                }
//            }

            // When CtrlMngrGetNumberCellsPaired() lags than the broadcast pairing.
            // It could be that the controller module received the broadcast pairing request earlier than completing the prp.
            // Check if controller module is still pairing with the cell modules.
            m_BpuBroadcastPairReqTimeout = BPU_BROADCAST_PAIR_REQ_TIMEOUT;
            m_BpuPairingState = BPU_PAIRING_DISABLE;
            break;
        }

        //
        case BPU_PAIRING_BROADCAST_WAITING_PAIRING_PAIRED:
        {
//            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Waiting for bpp command from the radio module. m_BpuBroadcastPairReqTimeout : %d",m_BpuBroadcastPairReqTimeout);

            if (!m_BpuBroadcastPairReqTimeout--) {
                ESP_LOGW(BPU_PAIRING_PROCESS_TAG, "Broadcast waiting for pairig paired (BPP) has timed-out. Exit BPU pairing process.");
                m_BpuPairingState = BPU_PAIRING_COMPLETED;
            }
            break;
        }

        // This will be set from the processCommand when we received bpp from the msp430 chip
        case BPU_PAIRING_BROADCAST_PAIRING_PAIRED:
        {
            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Broadcast pairing m_RadioPairedFlag received, (BPP).");

            m_BpuBroadcastPairReqTimeout = BPU_BROADCAST_PAIR_REQ_TIMEOUT;

            if ( m_BpuBroadcastPairedCntr < CtrlMngrGetNumberCellsPaired() ){
                m_BpuPairingState = BPU_PAIRING_WAITING_BROADCAST_REQUEST;
                //Send pst to the msp430 chip
                SendBroadCastStartPair();
            }else{
                m_BpuPairingState = BPU_PAIRING_COMPLETED;
            }

            break;
        }

        case BPU_PAIRING_COMPLETED:
        {
            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Broadcast Pairing Completed");
            m_BpuPairingState = BPU_PAIRING_DISABLE;
            break;
        }
        default:
        {
            m_BpuPairingState = BPU_PAIRING_DISABLE;
            break;
        }
    }
}

/*
 * Function     : GetBpuPairingState
 * Description  : Gets the Broadcast pairing state
 * Parameters   : None
 * Returns      : Broadcast pairing state
 */
Def_Bpu_PairingStates_e GetBpuPairingState()
{
    return m_BpuPairingState;
}

/*
 * Function     : SetBpuPairingState
 * Description  : Setting the state Machine of the Broadcast pairing process
 * Parameters   : Broadcast pairing state
 * Returns      : None
 */
void SetBpuPairingState(Def_Bpu_PairingStates_e state)
{
    m_BpuPairingState = state;
}

