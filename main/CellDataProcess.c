/*
 * GetCellDataProcessLoop.c
 *
 *  Created on: 31 Mar 2022
 *      Author: Marc.Lozarita
 */

#include <stdio.h>
#include "CellDataProcess.h"

#define CELL_DATA_WAITING_TIMEOUT                1000000   // microseconds

cellData_app_message_e m_GetCellDataStatus;
uint8_t m_CellIdCounter;
//uint8_t m_WaitingCounter;
uint8_t m_CellDataRequestTimer;
static bool m_OneCellModulePutToSleep;

// Queue handle used to manipulate the main queue of events
static QueueHandle_t mCellData_App_Queue_Handle;
static TaskHandle_t mCellData_Task_Handler = NULL;

static const char *GET_CELLDATA_PROCESS_TAG = "GET_CELLDATA_PROCESS";


/**
 * ESP32 timer configuration passed to esp_timer_create.
 */
const esp_timer_create_args_t cellData_req_time_out_args = {
        .callback = &cellData_req_time_out_callback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "cellTimeOut"
};

esp_timer_handle_t mCellDataTimerHanlder=NULL;



static void updateCellData(int cellid){
    CellData_t *cellData;
    cellData = CtrlMngrGetCellData2(cellid);
    cellData->status = false;
    cellData->volt = -999;
    cellData->bpuStatus = BPU_STATE_UNKNOWN;
    cellData->cellShuntStatus = false;
    cellData->cellSleepStatus = false;
    cellData->NtcResistanceEXT = -999;
    cellData->ntcRes = -999;
    cellData->cellAlarmStatus = true;
}

/*
 * Function     : ProcessCommandGetCellUpdate
 * Description  : Sending upd command to cell modules
 * Parameters   :
 * Returns      :
 */
static bool getCellDataUpdate(uint8_t cellId)
{
    char xbuffer[CELLBUFFERTRANSMITSIZE];

    CellData_t cellData = CtrlMngrGetCellData(cellId);
    memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);

    snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "upd %d %d %d",
//            cellData.cellid,
            m_CellIdCounter,
            cellData.bpuStatus,
            cellData.controlShunt
            );

    ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Send upd to cell module: upd %d %d %d",
            m_CellIdCounter,
            cellData.bpuStatus,
            cellData.controlShunt);

    if ( !UartTransmitMessage((uint8_t*)xbuffer, CELLBUFFERTRANSMITSIZE,  UART_NUM_CELL_MODULES) ){
        ESP_LOGE(GET_CELLDATA_PROCESS_TAG, "Failed to send command to cell id %d", cellId);
    }

    return true;
}



/*
 * Function     : GetCellDataProcessLoop
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void cellData_app_task()
{
    cellData_app_queue_message_t msg;

    ESP_ERROR_CHECK(esp_timer_create(&cellData_req_time_out_args, &mCellDataTimerHanlder));
    m_CellIdCounter = 1;
    cellData_app_send_message(GETCELLDATA_UPD);

    for (;;){

        if (xQueueReceive(mCellData_App_Queue_Handle, &msg, portMAX_DELAY)){

            switch(m_GetCellDataStatus)
            {
                case GETCELLDATA_SUSPENDED:
                    ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "Suspend acquiring of cell data. ");
                    m_CellIdCounter = 1;
                    if (esp_timer_is_active(mCellDataTimerHanlder)){
                        ESP_ERROR_CHECK(esp_timer_stop(mCellDataTimerHanlder));
                    }

                    break;

                case GETCELLDATA_UPD:

                    if ( CtrlMngrGetNumberCellsPaired() == 0){
                        ESP_LOGE(GET_CELLDATA_PROCESS_TAG, "No cells paired to this controller!!!");

                    } else {
                        getCellDataUpdate(m_CellIdCounter);
                        cellData_app_send_message(GETCELLDATA_WAITING_REQUEST);
                    }
                    break;

                case GETCELLDATA_WAITING_REQUEST:

                    ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Waiting for cell data of cell id: %d ",m_CellIdCounter);
                    if (!esp_timer_is_active(mCellDataTimerHanlder)){
                        ESP_ERROR_CHECK(esp_timer_start_once(mCellDataTimerHanlder, CELL_DATA_WAITING_TIMEOUT));
                    }else{
                        ESP_LOGW(GET_CELLDATA_PROCESS_TAG,"esp timer is still active. Stopping esp timer.");
                        ESP_ERROR_CHECK(esp_timer_stop(mCellDataTimerHanlder));
                        ESP_ERROR_CHECK(esp_timer_start_once(mCellDataTimerHanlder, CELL_DATA_WAITING_TIMEOUT));
                    }
                    break;

                case GETCELLDATA_RECEIVED:

                    if (esp_timer_is_active(mCellDataTimerHanlder)){
                       ESP_ERROR_CHECK(esp_timer_stop(mCellDataTimerHanlder));
                    }
                    ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Received data of cell id: %d ",m_CellIdCounter);

                    // Resets the failure counter when control module receives data from the cell module being requested.
                    CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr = 0;

                    if ( m_CellIdCounter < CtrlMngrGetNumberCellsPaired() ){
                        // Set to continue requesting cell data
                        m_CellIdCounter++;
                        cellData_app_send_message(GETCELLDATA_UPD);
                    } else {
                        // Received the last cell data. State transition to analyse the cell data.
                        cellData_app_send_message(GETCELLDATA_ANALYSED_ALL);
                    }

                    break;

                case GETCELLDATA_ANALYSED_ALL:
                {
                    ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Analysing all cell data gathered....");
                    // if one cell module requested for a sleep, then pull all cell modules to sleep.
                    if (m_OneCellModulePutToSleep == true){
                        SetCellModulesToSleep();
                        m_OneCellModulePutToSleep= false;
                    }
                    // Check cell data
                    CtrlMngrAnalysedCellMod();
                    m_CellIdCounter = 1; // reset back to cell id 1
                    cellData_app_send_message(GETCELLDATA_UPD);

                    break;
                }
                default:
                    ESP_LOGE(GET_CELLDATA_PROCESS_TAG, "Invalid GETCELLDATA STATES. Try retrieving from cell id 1 again.");
                    m_CellIdCounter = 1; // reset back to cell id 1
                    cellData_app_send_message(GETCELLDATA_UPD);
                    break;
            }
        }
    }
}

cellData_app_message_e GetCellDataProcessStatus()
{
    return m_GetCellDataStatus;
}


void SetOneCellModuleToSleep(bool value)
{
    m_OneCellModulePutToSleep = value;
}

BaseType_t cellData_app_send_message(cellData_app_message_e msgID)
{
    cellData_app_queue_message_t msg;
    msg.msgID = msgID;
    m_GetCellDataStatus = msg.msgID;
    return xQueueSend(mCellData_App_Queue_Handle, &msg, portMAX_DELAY);
}


void cellData_req_time_out_callback(void *arg)
{
   ++CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr;

   ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "Timed-out. rpd not received for cell id %d, with failed counter: %d",
            m_CellIdCounter,
            CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr);

   if (CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr > MAX_FAILURE_COUNT){
       updateCellData(m_CellIdCounter);
   }

   // rpd command not received. just proceed to the next cell module.
   if ( m_CellIdCounter < CtrlMngrGetNumberCellsPaired() ){
       // Set to continue requesting cell data
       m_CellIdCounter++;
       vTaskDelay(1000/portTICK_PERIOD_MS);
       cellData_app_send_message(GETCELLDATA_UPD);
   }else{
       // Received the last cell data. State transition to analyse the cell data.
       cellData_app_send_message(GETCELLDATA_ANALYSED_ALL);
   }
}



/*
 * Function     : GetCellDataProcessInit
 * Description  :
 * Parameters   :
 * Returns      :
 */
void CellDataProcessInit()
{
    esp_log_level_set(GET_CELLDATA_PROCESS_TAG, ESP_LOG_INFO);
    ESP_LOGI(GET_CELLDATA_PROCESS_TAG, "CellDataProcess Initialise");

    m_GetCellDataStatus = GETCELLDATA_UPD;
    m_CellIdCounter = 1; // points to first cell id.
//    m_WaitingCounter = 0;
    m_OneCellModulePutToSleep = false;

    mCellData_App_Queue_Handle = xQueueCreate(10,sizeof(cellData_app_queue_message_t));
    xTaskCreatePinnedToCore(&cellData_app_task, "cellData_app_task", 4096, NULL, 2, &mCellData_Task_Handler, 0);
}
