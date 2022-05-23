/*
 * BpuPairingProcess.c
 *
 *  Created on: 28 Mar 2022
 *      Author: Marc.Lozarita
 */

#include "BpuPairingProcess.h"


static const char *BPU_PAIRING_PROCESS_TAG = "BPU PAIRING PROCESS";
Def_Bpu_PairingStates_e m_BpuPairingState;
static uint8_t m_BpuBroadcastPairReqCntr;
static uint8_t m_BpuBroadcastPairReqTimeout = 20;

void BpuPairingProcessInit()
{
    esp_log_level_set(BPU_PAIRING_PROCESS_TAG, ESP_LOG_INFO);
    m_BpuPairingState = BPU_PAIRING_DISABLE;

    m_BpuBroadcastPairReqCntr = 0;
}

void BpuPairingProcessOp()
{
    CellData_t cellData;

    switch(GetBpuPairingState())
    {
        case BPU_PAIRING_DISABLE:
        {
            // Do nothing for now.
            m_BpuBroadcastPairReqCntr = 0;
            break;
        }
        case BPU_PAIRING_STARTED:
        {
            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "BPU Pairing started");
            //BPU Pairing started when PST command is received.

            vTaskDelay(1000/portTICK_PERIOD_MS);

            //Check if there is any cells paired already.
            if ( CtrlMngrGetNumberCellsPaired() > 0 )
            {
                m_BpuPairingState = BPU_PAIRING_WAITING_BROADCAST_REQUEST;
            }
            if (!m_BpuBroadcastPairReqTimeout--) {
                ESP_LOGE(BPU_PAIRING_PROCESS_TAG, "No cell modules paired. Disabling Pairing. ");
                m_BpuPairingState = BPU_PAIRING_COMPLETED;
                m_BpuBroadcastPairReqTimeout = 20;
            }

            //TODO: Timeout in case prq is not received by the conrtol module

            break;
        }
        //Waiting for the BPR command from the MSP chip
        case BPU_PAIRING_WAITING_BROADCAST_REQUEST:
        {

            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Waiting for Broadcast Pairing Request");
            //TODO: Make a counter for the waiting in case bpr is not received.
            if (!m_BpuBroadcastPairReqTimeout--) {
                ESP_LOGE(BPU_PAIRING_PROCESS_TAG, "No Broadcast Pairing Request received. Disabling Pairing. ");
                m_BpuPairingState = BPU_PAIRING_COMPLETED;
                m_BpuBroadcastPairReqTimeout = 20;
            }
            break;
        }
        // BPR command received from the MSP chip.
        // BPU_PAIRING_BROADCAST_REQUEST_RECEIVED will be set from the process command
        case BPU_PAIRING_BROADCAST_REQUEST_RECEIVED:
        {
            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Broadcast Pairing Request received.");
            m_BpuBroadcastPairReqCntr++;

            // Check if there is a paired cell modules.
            if (CtrlMngrGetNumberCellsPaired() == 0)
            {
                ESP_LOGE(BPU_PAIRING_PROCESS_TAG, "No cell modules paired in this controller");
                m_BpuPairingState = BPU_PAIRING_COMPLETED;
                break;
            }

            if (m_BpuBroadcastPairReqCntr <= CtrlMngrGetNumberCellsPaired() )
            {
                cellData = CtrlMngrGetCellData(m_BpuBroadcastPairReqCntr);
                ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Cell id: %d",cellData.cellid );
                SendBroadCastPairResp( cellData.cellid );
                m_BpuPairingState = BPU_PAIRING_WAITING_BROADCAST_REQUEST;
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

Def_Bpu_PairingStates_e GetBpuPairingState()
{
    return m_BpuPairingState;
}

void SetBpuPairingState(Def_Bpu_PairingStates_e state)
{
    m_BpuPairingState = state;
}

