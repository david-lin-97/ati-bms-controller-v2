/*
 * GetCellDataProcessLoop.c
 *
 *  Created on: 31 Mar 2022
 *      Author: Marc.Lozarita
 */

#include <stdio.h>
#include "CellDataProcess.h"

#define CELL_DATA_WAITING_TIMEOUT                2000000   // microseconds

cellData_app_message_e m_celldata_status;
uint8_t g_celldata_id_Cntr;
static bool m_one_cell_module_put_to_sleep;

// Queue handle used to manipulate the main queue of events
static QueueHandle_t m_celldata_app_queue_handle;
static TaskHandle_t m_celldata_task_handler = NULL;
static const char *CELLDATA_TAG = "GET_CELLDATA_PROCESS";
static esp_timer_handle_t m_celldata_timer_hanlder=NULL;

/**
 * ESP32 timer configuration passed to esp_timer_create.
 */
const esp_timer_create_args_t cellData_req_time_out_args = {
        .callback = &celldata_req_time_out_callback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "cellTimeOut"
};




/*
 * To store erroneous data to inform bpu that this cell id has been failing and set the alarm status to true.
 */
static void updateCellData(int cellid){
    cell_data_t *cellData;
    cellData = CtrlMngrGetCellData2(cellid);
    cellData->status = false;
    cellData->volt = -999;
    cellData->bpu_status = BPU_STATE_UNKNOWN;
    cellData->cell_shunt_status = false;
    cellData->cell_sleep_status = false;
    cellData->ntc_res_external = -999;
    cellData->ntc_res = -999;
    cellData->cell_alarm_status = true;
}

/*
 * Function     : get_celldata_update
 * Description  : Sending upd command to cell modules
 * Parameters   :
 * Returns      :
 */
static bool get_celldata_update(uint8_t cellId)
{
    char xbuffer[CELLBUFFERTRANSMITSIZE];

    cell_data_t cell_data = CtrlMngrGetCellData(cellId);
    memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);

    snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "upd %d %d %d",
            cell_data.cellid,
//            s_celldata_id_Cntr,
            cell_data.bpu_status,
            cell_data.control_shunt
            );

    ESP_LOGI(CELLDATA_TAG, "Send upd to cell module: upd %d %d %d",
            cell_data.cellid,
            cell_data.bpu_status,
            cell_data.control_shunt);

    if ( !UartTransmitMessage((uint8_t*)xbuffer, CELLBUFFERTRANSMITSIZE,  UART_NUM_CELL_MODULES) ){
        ESP_LOGE(CELLDATA_TAG, "Failed to send command to cell id %d", cellId);
    }

    return true;
}



/*
 * Function     : celldata_app_task
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void celldata_app_task()
{
    cellData_app_queue_message_t msg;

    ESP_ERROR_CHECK(esp_timer_create(&cellData_req_time_out_args, &m_celldata_timer_hanlder));
    g_celldata_id_Cntr = 1;
    celldata_app_send_message(GETCELLDATA_UPD);
    vTaskDelay(5000/portTICK_PERIOD_MS);

    for (;;){

        if (xQueueReceive(m_celldata_app_queue_handle, &msg, portMAX_DELAY)){

            switch(msg.msgID)
            {

                case GETCELLDATA_UPD:

                    if ( CtrlMngrGetNumberCellsPaired() == 0){
                        ESP_LOGE(CELLDATA_TAG, "No cells paired to this controller!!!");

                    } else {
                        get_celldata_update(g_celldata_id_Cntr);
                        celldata_app_send_message(GETCELLDATA_WAITING_REQUEST);
                    }
                    break;

                case GETCELLDATA_WAITING_REQUEST:

                    ESP_LOGD(CELLDATA_TAG, "Waiting for cell data of cell id: %d ",g_celldata_id_Cntr);
                    if (!esp_timer_is_active(m_celldata_timer_hanlder)){
                        ESP_ERROR_CHECK(esp_timer_start_once(m_celldata_timer_hanlder, CELL_DATA_WAITING_TIMEOUT));
                    }else{
                        ESP_LOGW(CELLDATA_TAG,"esp timer is still active. Stopping esp timer.");
                        ESP_ERROR_CHECK(esp_timer_stop(m_celldata_timer_hanlder));
                        ESP_ERROR_CHECK(esp_timer_start_once(m_celldata_timer_hanlder, CELL_DATA_WAITING_TIMEOUT));
                    }
                    break;

                case GETCELLDATA_RECEIVED:

                    if (esp_timer_is_active(m_celldata_timer_hanlder)){
                       ESP_ERROR_CHECK(esp_timer_stop(m_celldata_timer_hanlder));
                    }
                    ESP_LOGD(CELLDATA_TAG, "Received data of cell id: %d ",g_celldata_id_Cntr);

                    // Resets the failure counter when control module receives data from the cell module being requested.
                    CtrlMngrGetCellData2(g_celldata_id_Cntr)->cell_active_failure_cntr = 0;

                    if ( g_celldata_id_Cntr < CtrlMngrGetNumberCellsPaired() ){
                        // Set to continue requesting cell data
                        g_celldata_id_Cntr++;
                        ESP_LOGD(CELLDATA_TAG, "Incrementing s_celldata_id_Cntr: %d ",g_celldata_id_Cntr);
                        celldata_app_send_message(GETCELLDATA_UPD);
                    } else {
                        // Received the last cell data. State transition to analyse the cell data.
                        celldata_app_send_message(GETCELLDATA_ANALYSED_ALL);
                    }

                    break;

                case GETCELLDATA_ANALYSED_ALL:
                {
                    ESP_LOGI(CELLDATA_TAG, "Analysing all cell data gathered....");
                    // if one cell module requested for a sleep, then pull all cell modules to sleep.
                    if (m_one_cell_module_put_to_sleep == true){
                        SetCellModulesToSleep();
                        m_one_cell_module_put_to_sleep= false;
                    }
                    // Check cell data
                    CtrlMngrAnalysedCellMod();
                    g_celldata_id_Cntr = 1; // reset back to cell id 1
                    celldata_app_send_message(GETCELLDATA_UPD);

                    break;
                }
                default:
                    ESP_LOGE(CELLDATA_TAG, "Invalid GETCELLDATA STATES. Try retrieving from cell id 1 again.");
                    g_celldata_id_Cntr = 1; // reset back to cell id 1
                    celldata_app_send_message(GETCELLDATA_UPD);
                    break;
            }
        }
    }
}

void celldata_req_time_out_callback(void *arg)
{
   ++CtrlMngrGetCellData2(g_celldata_id_Cntr)->cell_active_failure_cntr;

   ESP_LOGW(CELLDATA_TAG, "Timed-out. rpd not received for cell id %d, with failed counter: %d",
            g_celldata_id_Cntr,
            CtrlMngrGetCellData2(g_celldata_id_Cntr)->cell_active_failure_cntr);

   if (CtrlMngrGetCellData2(g_celldata_id_Cntr)->cell_active_failure_cntr > MAX_FAILURE_COUNT){
       updateCellData(g_celldata_id_Cntr);
   }

   // rpd command not received. just proceed to the next cell module.
   if ( g_celldata_id_Cntr < CtrlMngrGetNumberCellsPaired() ){
       // Set to continue requesting cell data
       g_celldata_id_Cntr++;
       vTaskDelay(1000/portTICK_PERIOD_MS);
       celldata_app_send_message(GETCELLDATA_UPD);
   }else{
       // Received the last cell data. State transition to analyse the cell data.
       celldata_app_send_message(GETCELLDATA_ANALYSED_ALL);
   }
}

cellData_app_message_e get_cellData_status()
{
    return m_celldata_status;
}


void set_one_cell_module_to_sleep(bool value)
{
    m_one_cell_module_put_to_sleep = value;
}

BaseType_t celldata_app_send_message(cellData_app_message_e msgID)
{
    cellData_app_queue_message_t msg;
    msg.msgID = msgID;
    m_celldata_status = msg.msgID;
    return xQueueSend(m_celldata_app_queue_handle, &msg, portMAX_DELAY);
}

void resume_get_cell_data_task(){

    if (eTaskGetState(m_celldata_task_handler) == eSuspended ){
        vTaskResume(m_celldata_task_handler);
        ESP_LOGW(CELLDATA_TAG, "Resume get cell data.");
        g_celldata_id_Cntr = 1;
        celldata_app_send_message(GETCELLDATA_UPD);
    }else{
        ESP_LOGE(CELLDATA_TAG, "Resume get cell data failed.");
    }

}

void suspend_get_cell_data_task(){

    if (eTaskGetState(m_celldata_task_handler) != eSuspended ){
        ESP_LOGW(CELLDATA_TAG, "Suspending get cell data.");
        vTaskSuspend(m_celldata_task_handler);

        m_celldata_status = GETCELLDATA_SUSPENDED;
        if (esp_timer_is_active(m_celldata_timer_hanlder)){
            ESP_ERROR_CHECK(esp_timer_stop(m_celldata_timer_hanlder));
        }
        xQueueReset(m_celldata_app_queue_handle);
    }
}

/*
 * Function     : celldata_init
 * Description  :
 * Parameters   :
 * Returns      :
 */
void celldata_init()
{
    esp_log_level_set(CELLDATA_TAG, ESP_LOG_INFO);
    ESP_LOGI(CELLDATA_TAG, "CellDataProcess Initialise");

    m_celldata_status = GETCELLDATA_UPD;
    g_celldata_id_Cntr = 1; // points to first cell id.
    m_one_cell_module_put_to_sleep = false;

    m_celldata_app_queue_handle = xQueueCreate(10,sizeof(cellData_app_queue_message_t));
    xTaskCreatePinnedToCore(&celldata_app_task, "cellData_app_task", 4096, NULL, 2, &m_celldata_task_handler, 0);
}
