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




typedef enum pairing_app_message
{
    PAIRING_DISABLE=0,
    PAIRING_STARTED,
    PAIRING_WAITING_REQUEST,
    PAIRING_REQUESTED,
    PAIRING_CELLMODULES_COMPLETED,
    PAIRING_COMPLETED
}pairing_app_message_e;

/**
 * Structure for the message queue
 * @note Expand this based on application requirements e.g. add another type and parameter as required
 */
typedef struct pairing_app_queue_message
{
    pairing_app_message_e msgID;
} pairing_app_queue_message_t;

void pairing_init();
pairing_app_message_e get_pairing_status();
BaseType_t pairing_app_send_message(pairing_app_message_e msgID);
void pairing_req_time_out_callback(void *arg);
void resume_pairing_task();

#endif /* MAIN_PAIRINGPROCESS_H_ */
