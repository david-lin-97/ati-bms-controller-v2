/*
 * ExternalPairingProcess.h
 *
 *  Created on: 12 Oct 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_EXTERNALPAIRINGPROCESS_H_
#define MAIN_EXTERNALPAIRINGPROCESS_H_

#define EXT_DEVICE_SIGNAL_DETECTED      0x01
#define EXT_DEVICE_CMD_RECEIVE          0x10
#define EXT_DEVICE_PAIRING_START        0x11

typedef enum
{
    EXT_DEVICE_PAIRING_DISABLE=0,
    EXT_DEVICE_PAIRING_DETECTED,
    EXT_DEVICE_PAIRING_STARTED,
    EXT_DEVICE_PAIRING_WAIT_ACK,
    EXT_DEVICE_PAIRING_ACK,
    EXT_DEVICE_PAIRING_COMPLETED
}Def_ExtDev_PairingStates_e;

void ExternalPairingProcessInit();
void ExtDevPairingProcessOp();
Def_ExtDev_PairingStates_e GetExtDevPairingStatus();
void SetExtDevPairingStatus(Def_ExtDev_PairingStates_e pairstatus);


#endif /* MAIN_EXTERNALPAIRINGPROCESS_H_ */
