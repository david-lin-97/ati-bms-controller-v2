/*
 * PairingProcess.c
 *
 *  Created on: 10 Mar 2022
 *      Author: Marc.Lozarita
 */

#include "esp_log.h"
#include "PairingProcess.h"
#include "esp_timer.h"

#define PAIRING_REQ_TIMEOUT                      6000000 //microseconds



static const char *PAIRING_PROCESS_TAG = "PAIRING PROCESS";

static pairing_app_message_e mPairingStatus;
static uint8_t mCellPairingReqCntr;
// Queue handle used to manipulate the main queue of events
static QueueHandle_t mPairingAppQueueHandle;
static TaskHandle_t mPairingTaskHandler = NULL;

/**
 * ESP32 timer configuration passed to esp_timer_create.
 */
const esp_timer_create_args_t pairing_req_time_out_args = {
        .callback = &pairing_req_time_out_callback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "pairTimeOut"
};

esp_timer_handle_t mPairingReqResetHanlder;



static bool send_pairing_response(uint8_t cellid)
{
    uint16_t data_value[1];

    data_value[0] = (uint16_t)cellid;
    ESP_LOGI(PAIRING_PROCESS_TAG, "SendPairingResp: %d", cellid);
    uart_transmit_message("prp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL_MODULES);
    return true;
}

/*
 * Function     : pairing_app_task
 * Description  : pairing_app_task
 * Parameters   :
 * Returns      :
 */
static void pairing_app_task(void *pvParameters){

    cell_data_t *cellDataInfo;
    pairing_app_queue_message_t msg;
    pairing_app_send_message(PAIRING_DISABLE);

    for (;;){

        if (xQueueReceive(mPairingAppQueueHandle, &msg, portMAX_DELAY)){

            switch ( msg.msgID )
            {

            case PAIRING_DISABLE:
                ESP_LOGW(PAIRING_PROCESS_TAG, "Pairing Disabled.");
                //Do nothing....
                mCellPairingReqCntr = 0;
                vTaskSuspend(mPairingTaskHandler);
                break;

            case PAIRING_STARTED:
            {
                ESP_LOGW(PAIRING_PROCESS_TAG, "Cell Pairing started.");

                CtrlMngrSetNumberCellsPaired(0);  //reset the m_totalCellsPaired to 0.
                // Set the pairing state
                pairing_app_send_message(PAIRING_WAITING_REQUEST);
                // Send signal to the cell module
                PAIR_ACK_SIGNAL();

                break;
            }

            case PAIRING_WAITING_REQUEST:

                ESP_LOGW(PAIRING_PROCESS_TAG, "Waiting for Pairing Request from the cell module.");
                //Set timer for how long should we wait.....

                ESP_ERROR_CHECK(esp_timer_create(&pairing_req_time_out_args, &mPairingReqResetHanlder));
                ESP_ERROR_CHECK(esp_timer_start_once(mPairingReqResetHanlder, PAIRING_REQ_TIMEOUT));
                break;

            case PAIRING_REQUESTED:

                ESP_ERROR_CHECK(esp_timer_stop(mPairingReqResetHanlder));
                mCellPairingReqCntr++;

                // Set total number of paired cells
                CtrlMngrSetNumberCellsPaired(mCellPairingReqCntr);

                ESP_LOGW(PAIRING_PROCESS_TAG, "New paired cell module. m_CellPairingReqCntr: %d",mCellPairingReqCntr);

                //Set the new cell id.
                CtrlMngrSetCellid(mCellPairingReqCntr);
                cellDataInfo = CtrlMngrGetCellData2(mCellPairingReqCntr);
                cellDataInfo->cell_paired = true;
                cellDataInfo->bpu_paired = false; // force this to false and it will be set in the bpu pairing process

                // Send pairing response with cell id to the requesting cell module
                send_pairing_response(mCellPairingReqCntr);

                // Set back the pairing state to pairing request for another module.
                pairing_app_send_message(PAIRING_WAITING_REQUEST);

                break;

            case PAIRING_CELLMODULES_COMPLETED:

                ESP_LOGW( PAIRING_PROCESS_TAG, "Pairing completed. Paired cells: %d", mCellPairingReqCntr );

                if (!FlashWrite( m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED], mCellPairingReqCntr )){
                    pairing_app_send_message(PAIRING_DISABLE);
                } else {
                    pairing_app_send_message(PAIRING_COMPLETED);
                }

                break;

            case PAIRING_COMPLETED:

                ESP_LOGW( PAIRING_PROCESS_TAG, "Disabling pairing and start get cell data" );
                CtrlMngrSetNumberCellsPaired(mCellPairingReqCntr);
                pairing_app_send_message(PAIRING_DISABLE);
                cell_data_resume_task();// Start the process of sending upd commands to each cell modules
                break;
            default:
                pairing_app_send_message(PAIRING_DISABLE);
                break;
            }
        }
    }
}

/*
 * Function     : PairingInit
 * Description  : PairingInit
 * Parameters   :
 * Returns      :
 */
void PairingInit(){
    esp_log_level_set(PAIRING_PROCESS_TAG, ESP_LOG_DEBUG);
    ESP_LOGI(PAIRING_PROCESS_TAG, "Pairing Initialise");
    mPairingStatus = PAIRING_DISABLE;
    mCellPairingReqCntr     = 0;
    mPairingAppQueueHandle = xQueueCreate(5,sizeof(pairing_app_queue_message_t));
    xTaskCreatePinnedToCore(&pairing_app_task, "pairing_app_task", 4096, NULL, 1, &mPairingTaskHandler, 0);
}

/*
 * Function     : GetPairingStatus
 * Description  : GetPairingStatus
 * Parameters   :
 * Returns      :
 */
pairing_app_message_e GetPairingStatus(){
    return mPairingStatus;
}

/*
 * Function     : pairing_app_send_message
 * Description  : pairing_app_send_message
 * Parameters   :
 * Returns      :
 */
BaseType_t pairing_app_send_message(pairing_app_message_e msgID)
{
    pairing_app_queue_message_t msg;
    msg.msgID = msgID;
    mPairingStatus = msg.msgID;
    return xQueueSend(mPairingAppQueueHandle, &msg, portMAX_DELAY);
}

void pairing_req_time_out_callback(void *arg)
{
    ESP_LOGW(PAIRING_PROCESS_TAG, "Pairing request timed-out.");
    ESP_ERROR_CHECK(esp_timer_delete(mPairingReqResetHanlder));
    pairing_app_send_message(PAIRING_CELLMODULES_COMPLETED);
}

void ResumePairingTask(){
    if (eTaskGetState(mPairingTaskHandler) == eSuspended ){
        vTaskResume(mPairingTaskHandler);
        ESP_LOGW(PAIRING_PROCESS_TAG, "Resume suspended mPairingTaskHandler.");
    }
}

