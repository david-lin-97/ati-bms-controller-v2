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

typedef enum external_pairing_app_message
{
    EXT_DEVICE_PAIRING_DISABLE=0,
    EXT_DEVICE_PAIRING_DETECTED,
    EXT_DEVICE_PAIRING_WAITING_POLL_IN,
    EXT_DEVICE_PAIRING_WAITING_COMMAND,
    EXT_DEVICE_PAIRING_STARTED,
    EXT_DEVICE_PAIRING_WAIT_ACK,
    EXT_DEVICE_PAIRING_ACK,
    EXT_DEVICE_PAIRING_COMPLETED
}external_pairing_app_message_e;

/**
 * Structure for the message queue
 * @note Expand this based on application requirements e.g. add another type and parameter as required
 */
typedef struct external_pairing_app_queue_message
{
        external_pairing_app_message_e msgID;
} external_pairing_app_queue_message_t;

void ExternalPairingProcessInit();
void ExtDevPairingProcessOp();
external_pairing_app_message_e GetExtDevPairingStatus();
//void SetExtDevPairingStatus(external_pairing_app_message_e pairstatus);

void extenal_pairing_req_time_out_callback(void *arg);
BaseType_t external_pairing_app_send_message(external_pairing_app_message_e msgID);
void resume_external_pairing_task();


#endif /* MAIN_EXTERNALPAIRINGPROCESS_H_ */
