/*
 * ExternalPairingProcess.h
 *
 *  Created on: 12 Oct 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_EXTERNALPAIRINGPROCESS_H_
#define MAIN_EXTERNALPAIRINGPROCESS_H_

#define EXTERNAL_PAIRING_SIGNAL_IDLE          0x00
#define EXTERNAL_PAIRING_SIGNAL_DETECTED      0x01
#define EXTERNAL_PAIRING_CMD_RECEIVE          0x10
#define EXTERNAL_PAIRING_START                0x11 // When EXTERNAL_PAIRING_SIGNAL_DETECTED and EXTERNAL_PAIRING_CMD_RECEIVE were received.

typedef enum external_pairing_app_message
{
    EXTERNAL_PAIRING_DISABLE=0,
    EXTERNAL_PAIRING_DETECTED,
    EXTERNAL_PAIRING_WAITING_POLL_IN,
    EXTERNAL_PAIRING_WAITING_COMMAND,
    EXTERNAL_PAIRING_STARTED,
    EXTERNAL_PAIRING_WAIT_ACK,
    EXTERNAL_PAIRING_ACK
}external_pairing_app_message_e;

/**
 * Structure for the message queue
 * @note Expand this based on application requirements e.g. add another type and parameter as required
 */
typedef struct external_pairing_app_queue_message
{
        external_pairing_app_message_e msgID;
} external_pairing_app_queue_message_t;

void external_pairing_init();
external_pairing_app_message_e get_external_pairing_state();
void extenal_pairing_req_time_out_callback(void *arg);
BaseType_t external_pairing_app_send_message(external_pairing_app_message_e msgID);
void resume_external_pairing_task();


#endif /* MAIN_EXTERNALPAIRINGPROCESS_H_ */
