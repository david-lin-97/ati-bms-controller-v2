/*
 * GetCellDataProcessLoop.h
 *
 *  Created on: 31 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_CELLDATAPROCESS_H_
#define MAIN_CELLDATAPROCESS_H_

#include "ProcessCommand.h"

typedef enum cellData_app_message
{
    GETCELLDATA_SUSPENDED=0,
    GETCELLDATA_UPD,
    GETCELLDATA_WAITING_REQUEST,
    GETCELLDATA_RECEIVED,
    GETCELLDATA_ANALYSED_ALL

}cellData_app_message_e;

/**
 * Structure for the message queue
 * @note Expand this based on application requirements e.g. add another type and parameter as required
 */
typedef struct cellData_app_queue_message
{
    cellData_app_message_e msgID;
} cellData_app_queue_message_t;


void celldata_init();
void CellDataProcessLoop();

void SetCellDataProcessStatus(cellData_app_message_e state);
cellData_app_message_e get_cellData_status();
void set_one_cell_module_to_sleep(bool value);

BaseType_t celldata_app_send_message(cellData_app_message_e msgID);
void celldata_req_time_out_callback(void *arg);
void resume_get_cell_data_task();
void suspend_get_cell_data_task();


#endif /* MAIN_CELLDATAPROCESS_H_ */
