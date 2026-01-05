/*
 * GetCellDataProcessLoop.c
 *
 *  Created on: 31 Mar 2022
 *      Author: Marc.Lozarita
 */

#include <stdint.h>
#include <stdio.h>
#include "CellDataProcess.h"
#include "LedStatusUpdate.h"
#include "esp_timer.h"

#define CELL_DATA_WAITING_TIMEOUT                2000000   // microseconds
#define CHECK_CELL_DATA_CMD_TIMEOUT              (600*MICROSECOND)

uint32_t packVolt = 0;
cellData_app_message_e m_celldata_status;
uint8_t g_celldata_id_Cntr;
static bool m_one_cell_module_put_to_sleep;
///////////////////////////////
uint8_t g_cell_timeout_Cntr;
//////////////////////////////

// Queue handle used to manipulate the main queue of events
static QueueHandle_t m_celldata_app_queue_handle;
static TaskHandle_t m_celldata_task_handler = NULL;
static const char *CELLDATA_TAG = "GET_CELLDATA_PROCESS";
static esp_timer_handle_t m_celldata_timer_hanlder=NULL;
esp_timer_handle_t s_check_cell_data_command_time_out_hanlder=NULL;
extern uint8_t g_alarm_led;

/**
 * ESP32 timer configuration passed to esp_timer_create.
 */
const esp_timer_create_args_t cellData_req_time_out_args = {
        .callback = &celldata_req_time_out_callback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "cellTimeOut"
};

/**
 * ESP32 timer configuration passed to esp_timer_create.
 */
const esp_timer_create_args_t check_cell_data_command_time_out_args = {
        .callback = &check_cell_data_command_time_out_callback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "celTimeOut"
};


static void resetCellId(uint8_t cellId){

    uint16_t data_value[1];
    data_value[0] = (uint16_t)cellId;
    ESP_LOGW(CELLDATA_TAG, "CellId %d not responding. Cell will be automatically reset", cellId);
    uart_transmit_message("rst", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
}

/*
 * Function     : analysed_cell_data
 * Description  : Checks for how many cell modules are awake. If more than half is still sleeping,
 *              : put the control module back to sleep, otherwise control module proceed as normal.
 * Parameters   :
 * Returns      :
 */
static void cell_data_analysis(){

        uint16_t cell_fail_ctr=0;
        uint16_t cell_alarm_ctr=0;
        cell_data_t *cell_data;

		packVolt = 0;
        for ( int x =1; x <= CtrlMngrGetNumberCellsPaired(); x++ )
        {
            cell_data = CtrlMngrGetCellData2(x);
            packVolt += cell_data->volt;
            // Check if cell is still in sleeping mode by counting the failure response from the upd command.
            if ( cell_data->cell_active_failure_cntr > 0 ){
                cell_fail_ctr++;
                ///////////////////
                g_cell_timeout_Cntr++;
                ///////////////////
            }

            if ( cell_data->cell_alarm_status == true ){
                cell_alarm_ctr++;
            }

            // Cell not responding for the upd commands. try to reset the cell id.
            if ( cell_data->cell_active_failure_cntr > MAX_CELLFAILURE_COUNT_RESET ){
//                resetCellId(x);
                // Reset the failure counter to MAX_FAILURE_COUNT. This will tag that no cell data will be transmitted to bpu.
                cell_data->cell_active_failure_cntr = MAX_FAILURE_COUNT;
//                vTaskDelay(5000/portTICK_PERIOD_MS);
            }
        }

//        if ( (m_device.powerSupply == POWER_SUPPLY_BATTERY) && (m_ControlStatus.control_sleep_status == true) )
//        {
//            // If the number of cells that are not responding is greater than half the number of total paired cells, then
//            // put the control module to sleep.
//            if ( cellFailCntr > ( m_totalCellsPaired / 2 ) ){
//                ESP_LOGW(CONTROL_MANAGER_TAG,"Wake up cells not enough. Control module back to sleep. cellFailCntr: %d", cellFailCntr);
//                sendControlModToSleep();
//            }else{
//                ESP_LOGW(CONTROL_MANAGER_TAG,"Control module should be awake from now on....");
//                m_ControlStatus.control_sleep_status= false;
//                FlashWrite(m_NVM_KeyString[NVM_CONTROL_MOD_SLEEP_STATUS], 0);
//            }
//        }

        if ( cell_alarm_ctr > 0 && !IS_ERR_CELL_LOOP_ENABLE() ){
            g_alarm_led |= ALARM_LED_ON;
            ERR_CELL_LOOP_ENABLE();
        }

        // To clear out the ERR_CELL_LOOP and RED LED
        if ( cell_alarm_ctr == 0 && IS_ERR_CELL_LOOP_ENABLE() ){
            g_alarm_led ^= ALARM_LED_ON;
            ERR_CELL_LOOP_DISABLE();
        }
}
/*
 * To store erroneous data to inform bpu that this cell id has been failing and set the alarm status to true.
 */
static void cell_data_error_update(int cellid){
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

    uint16_t param[3];
    cell_data_t cell_data = CtrlMngrGetCellData(cellId);

    param[0] = cell_data.cellid;
    param[1] = cell_data.bpu_status;
    param[2] = cell_data.control_shunt;

    ESP_LOGD(CELLDATA_TAG, "Send upd to cell module: upd %d %d %d",
            cell_data.cellid,
            cell_data.bpu_status,
            cell_data.control_shunt);

    if ( !uart_transmit_message("upd", param, sizeof(param)/sizeof(param[0]), UART_NUM_CELL) ){
        ESP_LOGE(CELLDATA_TAG, "Failed to send command to cell id %d", cellId);
    }

    check_for_checksum_error();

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

    ESP_ERROR_CHECK(esp_timer_create(&check_cell_data_command_time_out_args, &s_check_cell_data_command_time_out_hanlder));
    ESP_ERROR_CHECK(esp_timer_start_once(s_check_cell_data_command_time_out_hanlder, CHECK_CELL_DATA_CMD_TIMEOUT));

    g_celldata_id_Cntr = 1;
    cell_data_app_send_message(GETCELLDATA_UPD);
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
                        cell_data_app_send_message(GETCELLDATA_WAITING_REQUEST);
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
                        cell_data_app_send_message(GETCELLDATA_UPD);
                    } else {
                        // Received the last cell data. State transition to analyse the cell data.
                        cell_data_app_send_message(GETCELLDATA_ANALYSED_ALL);
                    }

                    break;

                case GETCELLDATA_ANALYSED_ALL:
                {
                    ESP_LOGD(CELLDATA_TAG, "Analysing all cell data gathered....");
                    // if one cell module requested for a sleep, then pull all cell modules to sleep.
                    if (m_one_cell_module_put_to_sleep == true){
                        SetCellModulesToSleep();
                        m_one_cell_module_put_to_sleep= false;
                    }
                    // Check cell data
                    cell_data_analysis();
                    g_celldata_id_Cntr = 1; // reset back to cell id 1


                    vTaskDelay(200/portTICK_PERIOD_MS);
                    cell_data_app_send_message(GETCELLDATA_UPD);

                    if (esp_timer_is_active(s_check_cell_data_command_time_out_hanlder)){
                        ESP_ERROR_CHECK(esp_timer_stop(s_check_cell_data_command_time_out_hanlder));
                        ESP_ERROR_CHECK(esp_timer_start_once(s_check_cell_data_command_time_out_hanlder, CHECK_CELL_DATA_CMD_TIMEOUT));
                    }else{
                        ESP_ERROR_CHECK(esp_timer_start_once(s_check_cell_data_command_time_out_hanlder, CHECK_CELL_DATA_CMD_TIMEOUT));
                    }

                    break;
                }
                default:
                    ESP_LOGE(CELLDATA_TAG, "Invalid GETCELLDATA STATES. Try retrieving from cell id 1 again.");
                    g_celldata_id_Cntr = 1; // reset back to cell id 1
                    cell_data_app_send_message(GETCELLDATA_UPD);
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
       cell_data_error_update(g_celldata_id_Cntr);
   }

   // rpd command not received. just proceed to the next cell module.
   if ( g_celldata_id_Cntr < CtrlMngrGetNumberCellsPaired() ){
       // Set to continue requesting cell data
       g_celldata_id_Cntr++;
       vTaskDelay(1000/portTICK_PERIOD_MS);
       cell_data_app_send_message(GETCELLDATA_UPD);
   }else{
       // Received the last cell data. State transition to analyse the cell data.
       cell_data_app_send_message(GETCELLDATA_ANALYSED_ALL);
   }
}

cellData_app_message_e cell_data_get_status()
{
    return m_celldata_status;
}


void set_one_cell_module_to_sleep(bool value)
{
    m_one_cell_module_put_to_sleep = value;
}

BaseType_t cell_data_app_send_message(cellData_app_message_e msgID)
{
    cellData_app_queue_message_t msg;
    msg.msgID = msgID;
    m_celldata_status = msg.msgID;
    return xQueueSend(m_celldata_app_queue_handle, &msg, portMAX_DELAY);
}

void cell_data_resume_task(){
#ifndef DUMMY_CELL_DATA_TEST
    if (eTaskGetState(m_celldata_task_handler) == eSuspended ){
        vTaskResume(m_celldata_task_handler);
        ESP_LOGW(CELLDATA_TAG, "Resume get cell data.");
        g_celldata_id_Cntr = 1;
        cell_data_app_send_message(GETCELLDATA_UPD);
    }
#endif
}


void cell_data_suspend_task(){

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
 * Time out call back to check that cellDataProcess task is still active.
 * This is to ensure that cell data is always up to date.
 */
void check_cell_data_command_time_out_callback(void *arg)
{
    ESP_LOGW(CELLDATA_TAG,"Checking cell data task");
    cell_data_resume_task();
    ESP_ERROR_CHECK(esp_timer_start_once(s_check_cell_data_command_time_out_hanlder, CHECK_CELL_DATA_CMD_TIMEOUT));
}


/*
 * Function     : celldata_init
 * Description  :
 * Parameters   :
 * Returns      :
 */
void cell_data_init()
{
    esp_log_level_set(CELLDATA_TAG, ESP_LOG_INFO);
    ESP_LOGI(CELLDATA_TAG, "CellDataProcess Initialise");

    m_celldata_status = GETCELLDATA_UPD;
    g_celldata_id_Cntr = 1; // points to first cell id.
    m_one_cell_module_put_to_sleep = false;

    m_celldata_app_queue_handle = xQueueCreate(10,sizeof(cellData_app_queue_message_t));
    xTaskCreatePinnedToCore(&celldata_app_task, "cellData_app_task", 4096, NULL, 2, &m_celldata_task_handler, 0);
}
