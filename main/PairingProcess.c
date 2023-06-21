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



static const char *PAIRING_TAG = "PAIRING PROCESS";

static pairing_app_message_e m_pairing_status;
static uint8_t m_cell_pairing_request_ctr;
// Queue handle used to manipulate the main queue of events
static QueueHandle_t m_pairing_app_queue_handle;
static TaskHandle_t m_pairing_task_handler = NULL;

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
    ESP_LOGI(PAIRING_TAG, "SendPairingResp: %d", cellid);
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

        if (xQueueReceive(m_pairing_app_queue_handle, &msg, portMAX_DELAY)){

            switch ( msg.msgID )
            {

            case PAIRING_DISABLE:
                ESP_LOGW(PAIRING_TAG, "Pairing Disabled.");
                //Do nothing....
                m_cell_pairing_request_ctr = 0;
                vTaskSuspend(m_pairing_task_handler);
                break;

            case PAIRING_STARTED:
            {
                ESP_LOGW(PAIRING_TAG, "Cell Pairing started.");

                CtrlMngrSetNumberCellsPaired(0);  //reset the m_totalCellsPaired to 0.
                // Set the pairing state
                pairing_app_send_message(PAIRING_WAITING_REQUEST);
                // Send signal to the cell module
                PAIR_ACK_SIGNAL();

                break;
            }

            case PAIRING_WAITING_REQUEST:

                ESP_LOGW(PAIRING_TAG, "Waiting for Pairing Request from the cell module.");
                //Set timer for how long should we wait.....

                ESP_ERROR_CHECK(esp_timer_create(&pairing_req_time_out_args, &mPairingReqResetHanlder));
                ESP_ERROR_CHECK(esp_timer_start_once(mPairingReqResetHanlder, PAIRING_REQ_TIMEOUT));
                break;

            case PAIRING_REQUESTED:

                ESP_ERROR_CHECK(esp_timer_stop(mPairingReqResetHanlder));
                m_cell_pairing_request_ctr++;

                // Set total number of paired cells
                CtrlMngrSetNumberCellsPaired(m_cell_pairing_request_ctr);

                ESP_LOGW(PAIRING_TAG, "New paired cell module. m_CellPairingReqCntr: %d",m_cell_pairing_request_ctr);

                //Set the new cell id.
                CtrlMngrSetCellid(m_cell_pairing_request_ctr);
                cellDataInfo = CtrlMngrGetCellData2(m_cell_pairing_request_ctr);
                cellDataInfo->cell_paired = true;
                cellDataInfo->bpu_paired = false; // force this to false and it will be set in the bpu pairing process

                // Send pairing response with cell id to the requesting cell module
                send_pairing_response(m_cell_pairing_request_ctr);

                // Set back the pairing state to pairing request for another module.
                pairing_app_send_message(PAIRING_WAITING_REQUEST);

                break;

            case PAIRING_CELLMODULES_COMPLETED:

                ESP_LOGW( PAIRING_TAG, "Pairing completed. Paired cells: %d", m_cell_pairing_request_ctr );

                if (!FlashWrite( m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED], m_cell_pairing_request_ctr )){
                    pairing_app_send_message(PAIRING_DISABLE);
                } else {
                    pairing_app_send_message(PAIRING_COMPLETED);
                }

                break;

            case PAIRING_COMPLETED:

                ESP_LOGW( PAIRING_TAG, "Disabling pairing and start get cell data" );
                CtrlMngrSetNumberCellsPaired(m_cell_pairing_request_ctr);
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
void pairing_init(){
    esp_log_level_set(PAIRING_TAG, ESP_LOG_DEBUG);
    ESP_LOGI(PAIRING_TAG, "Pairing Initialise");
    m_pairing_status = PAIRING_DISABLE;
    m_cell_pairing_request_ctr     = 0;
    m_pairing_app_queue_handle = xQueueCreate(5,sizeof(pairing_app_queue_message_t));
    xTaskCreatePinnedToCore(&pairing_app_task, "pairing_app_task", 4096, NULL, 1, &m_pairing_task_handler, 0);
}

/*
 * Function     : GetPairingStatus
 * Description  : GetPairingStatus
 * Parameters   :
 * Returns      :
 */
pairing_app_message_e get_pairing_status(){
    return m_pairing_status;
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
    m_pairing_status = msg.msgID;
    return xQueueSend(m_pairing_app_queue_handle, &msg, portMAX_DELAY);
}

void pairing_req_time_out_callback(void *arg)
{
    ESP_LOGW(PAIRING_TAG, "Pairing request timed-out.");
    ESP_ERROR_CHECK(esp_timer_delete(mPairingReqResetHanlder));
    pairing_app_send_message(PAIRING_CELLMODULES_COMPLETED);
}

void resume_pairing_task(){
    if (eTaskGetState(m_pairing_task_handler) == eSuspended ){
        vTaskResume(m_pairing_task_handler);
        ESP_LOGW(PAIRING_TAG, "Resume suspended mPairingTaskHandler.");
    }
}

