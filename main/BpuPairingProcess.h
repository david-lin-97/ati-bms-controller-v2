/*
 * BpuPairingProcess.h
 *
 *  Created on: 28 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_BPUPAIRINGPROCESS_H_
#define MAIN_BPUPAIRINGPROCESS_H_

#include "ControlManager.h"
#include "ProcessCommand.h"

typedef enum
{
    BPU_PAIRING_DISABLE=0,
    BPU_PAIRING_STARTED,
    BPU_PAIRING_WAITING_BROADCAST_REQUEST,
    BPU_PAIRING_BROADCAST_REQUEST_RECEIVED,
    BPU_PAIRING_BROADCAST_WAITING_PAIRING_PAIRED,
    BPU_PAIRING_BROADCAST_PAIRING_PAIRED,
    BPU_PAIRING_COMPLETED
}Def_Bpu_PairingStates_e;




void BpuPairingProcessInit();
Def_Bpu_PairingStates_e GetBpuPairingState();
void SetBpuPairingState(Def_Bpu_PairingStates_e state);


void BpuPairingProcessOp();

#endif /* MAIN_BPUPAIRINGPROCESS_H_ */
