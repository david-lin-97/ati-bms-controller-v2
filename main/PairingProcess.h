/*
 * PairingProcess.h
 *
 *  Created on: 10 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_PAIRINGPROCESS_H_
#define MAIN_PAIRINGPROCESS_H_


#include "ControlManager.h"
#include "ProcessCommand.h"




typedef enum
{
    PAIRING_DISABLE=0,
    PAIRING_STARTED,
    PAIRING_WAITING_REQUEST,
    PAIRING_REQUESTED,
    PAIRING_CELLMODULES_COMPLETED,
    PAIRING_ACCEPT_BROADCAST_REQ,
    PAIRING_COMPLETED
}DefPairingStates_e;

void PairingInit();
void PairingProcessOp();
void PairingProcess();
DefPairingStates_e GetPairingStatus();
void SetPairingStatus(DefPairingStates_e pairstatus);
void PairingResponse ();
void PairingProcessCompleted();

#endif /* MAIN_PAIRINGPROCESS_H_ */
