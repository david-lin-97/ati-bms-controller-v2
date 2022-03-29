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

void BpuPairingProcessInit()
{
    esp_log_level_set(BPU_PAIRING_PROCESS_TAG, ESP_LOG_NONE);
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
        }
            break;
        case BPU_PAIRING_STARTED:
        {
            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "BPU Pairing started");
            //BPU Pairing started when PST command is received.

            //Check if there is any cells paired already.
            if ( CtrlMngrGetNumberCellsPaired() > 0 )
            {
                m_BpuPairingState = BPU_PAIRING_WAITING_BROADCAST_REQUEST;
            }

            break;
        }
        case BPU_PAIRING_WAITING_BROADCAST_REQUEST:
        {

            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Waiting for Broadcast Pairing Request");
            //TODO: Make a counter for the waiting.
            break;
        }
        case BPU_PAIRING_BROADCAST_REQUEST_RECEIVED:
        {
            ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Broadcast Pairing Request received.");

            //TODO: Check if the current cell has been paired to the bpu. If not, send a pair response with the cell id.
            if (m_BpuBroadcastPairReqCntr == CtrlMngrGetNumberCellsPaired() )
            {
                SetBpuPairingState(BPU_PAIRING_COMPLETED);
            }
            else
            {
                cellData = CtrlMngrGetCellData(m_BpuBroadcastPairReqCntr);

                ESP_LOGI(BPU_PAIRING_PROCESS_TAG, "Cell id: %d",cellData.cellid );
//                SendBroadCastPairResp( m_BpuBroadcastPairReqCntr );
                SendBroadCastPairResp( cellData.cellid );

                 m_BpuBroadcastPairReqCntr++;
                 m_BpuPairingState = BPU_PAIRING_WAITING_BROADCAST_REQUEST;
            }

            break;
        }
        case BPU_PAIRING_COMPLETED:
        {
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

