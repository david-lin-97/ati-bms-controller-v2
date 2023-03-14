/*
 * GetCellDataProcessLoop.c
 *
 *  Created on: 31 Mar 2022
 *      Author: Marc.Lozarita
 */

#include <stdio.h>
#include "CellDataProcess.h"

#define CELL_DATA_WAITING_TIMEOUT                3000000   // microseconds

cellData_app_message_e m_GetCellDataStatus;
uint8_t m_CellIdCounter;
uint8_t m_WaitingCounter;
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

esp_timer_handle_t mCellDataReqResetHanlder;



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
 * Function     : GetCellDataProcessLoop
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void cellData_app_task()
{
    cellData_app_queue_message_t msg;

    cellData_app_send_message(GETCELLDATA_UPD);

    // if one cell module requested for a sleep, then pull all cell modules to sleep.
//    if (m_OneCellModulePutToSleep == true){
//        SetCellModulesToSleep();
//        m_OneCellModulePutToSleep= false;
//    }

    for (;;){

        if (xQueueReceive(mCellData_App_Queue_Handle, &msg, portMAX_DELAY)){

            switch(m_GetCellDataStatus)
            {
                case GETCELLDATA_SUSPENDED:
                    ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Acquiring cell data suspended. ");
                    m_CellIdCounter = 1;
                    m_WaitingCounter = 0;
                    break;

                case GETCELLDATA_UPD:

                    if ( CtrlMngrGetNumberCellsPaired() == 0)
                    {
                        ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "No cells paired to this controller!!!");

                    } else {

                        m_CellDataRequestTimer = 0;

                        if ( !ProcessCommandGetCellUpdate(m_CellIdCounter) )
                        {
                            ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "Failed to send the upd command to cell id: %d",m_CellIdCounter );
                            // Do not re-send the upd command, instead just proceed to the next cell modules.

                            //Check if the cell id counter is in the last paired cells and reset the counter back to 1.
                            if ( m_CellIdCounter == CtrlMngrGetNumberCellsPaired() )
                            {
                                m_CellIdCounter = 1;
                            }
                        }
                        else
                        {
                            // Change status to waiting
    //                        m_GetCellDataStatus = GETCELLDATA_WAITING_REQUEST;
                            cellData_app_send_message(GETCELLDATA_WAITING_REQUEST);
                        }
                    }
                    break;

                case GETCELLDATA_WAITING_REQUEST:
                    ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Waiting for cell data of cell id: %d ",m_CellIdCounter);

                    ESP_ERROR_CHECK(esp_timer_create(&cellData_req_time_out_args, &mCellDataReqResetHanlder));
                    ESP_ERROR_CHECK(esp_timer_start_once(mCellDataReqResetHanlder, CELL_DATA_WAITING_TIMEOUT));

                    break;
                    //                    if ( m_CellDataRequestTimer > CELL_DATA_WAITING_TIMEOUT )
//                    {
//                        ++CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr;
//
//                        ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "Timed-out. rpd not received for cell id %d, with failed counter: %d",
//                                m_CellIdCounter,
//                                CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr);
//
//                        if (CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr > MAX_FAILURE_COUNT){
//                            updateCellData(m_CellIdCounter);
//                        }
//
//
//                        // rpd command not received. just proceed to the next cell module.
//                        if ( m_CellIdCounter < CtrlMngrGetNumberCellsPaired() )
//                        {
//                            // Set to continue requesting cell data
//                            m_CellIdCounter++;
////                            m_GetCellDataStatus = GETCELLDATA_UPD;
//                            cellData_app_send_message(GETCELLDATA_UPD);
//                        }else
//                        {
//                            // Received the last cell data. State transition to analyse the cell data.
////                            m_GetCellDataStatus = GETCELLDATA_ANALYSED_ALL;
//                            cellData_app_send_message(GETCELLDATA_ANALYSED_ALL);
//
//                        }
//
//                        break;
//                    }
//                    m_CellDataRequestTimer++;


                case GETCELLDATA_RECEIVED:

                    ESP_ERROR_CHECK(esp_timer_stop(mCellDataReqResetHanlder));
                    ESP_LOGD(GET_CELLDATA_PROCESS_TAG, "Received data of cell id: %d ",m_CellIdCounter);

                    // Resets the failure counter when control module receives data from the cell module being requested.
                    CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr = 0;

                    if ( m_CellIdCounter < CtrlMngrGetNumberCellsPaired() )
                    {
                        // Set to continue requesting cell data
                        m_CellIdCounter++;
//                        m_GetCellDataStatus = GETCELLDATA_UPD;
                        cellData_app_send_message(GETCELLDATA_UPD);
                    }else
                    {
                        // Received the last cell data. State transition to analyse the cell data.
//                        m_GetCellDataStatus = GETCELLDATA_ANALYSED_ALL;
                        cellData_app_send_message(GETCELLDATA_ANALYSED_ALL);
                    }

                    break;

                case GETCELLDATA_ANALYSED_ALL:
                {
                    ESP_LOGI(GET_CELLDATA_PROCESS_TAG, "Analysing all cell data gathered....");
                    // Check the cell data
                    CtrlMngrAnalysedCellMod();
                    m_CellIdCounter = 1; // reset back to cell id 1
//                    m_GetCellDataStatus = GETCELLDATA_UPD;
                    cellData_app_send_message(GETCELLDATA_UPD);
                    break;
                }
                default:
                    ESP_LOGE(GET_CELLDATA_PROCESS_TAG, "Invalid GETCELLDATA STATES. Try retrieving from cell id 1 again.");
                    m_CellIdCounter = 1; // reset back to cell id 1
//                    m_GetCellDataStatus = GETCELLDATA_UPD;
                    cellData_app_send_message(GETCELLDATA_UPD);
                    break;
            }
        }
    }
}

void SetCellDataProcessStatus(cellData_app_message_e state)
{
    m_GetCellDataStatus = state;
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
    ESP_LOGW(GET_CELLDATA_PROCESS_TAG, "Timed-out. rpd not received for cell id %d, with failed counter: %d",
            m_CellIdCounter,
            CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr);

    ESP_ERROR_CHECK(esp_timer_delete(mCellDataReqResetHanlder));

    ++CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr;

   if (CtrlMngrGetCellData2(m_CellIdCounter)->cellActiveFailureCntr > MAX_FAILURE_COUNT){
       updateCellData(m_CellIdCounter);
   }

   // rpd command not received. just proceed to the next cell module.
   if ( m_CellIdCounter < CtrlMngrGetNumberCellsPaired() )
   {
       // Set to continue requesting cell data
       m_CellIdCounter++;
       // m_GetCellDataStatus = GETCELLDATA_UPD;
       cellData_app_send_message(GETCELLDATA_UPD);
   }else
   {
       // Received the last cell data. State transition to analyse the cell data.
       // m_GetCellDataStatus = GETCELLDATA_ANALYSED_ALL;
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
    m_WaitingCounter = 0;
    m_OneCellModulePutToSleep = false;

    mCellData_App_Queue_Handle = xQueueCreate(10,sizeof(cellData_app_queue_message_t));
    xTaskCreatePinnedToCore(&cellData_app_task, "cellData_app_task", 4096, NULL, 1, &mCellData_Task_Handler, 0);
}
