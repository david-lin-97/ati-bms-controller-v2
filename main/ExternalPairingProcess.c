/*
 * ExternalPairingProcess.c
 *
 *  Created on: 12 Oct 2022
 *      Author: Marc.Lozarita
 */

#include "esp_log.h"
#include <stdbool.h>
#include <cJSON.h>
#include <CommonStrings.h>

#include "ControlManager.h"
#include "ExternalPairingProcess.h"
#include "Http.h"
#include "esp_timer.h"


#define EXTDEVICE_PAIRING_REQ_TIMEOUT                      5000000 // microseconds

static const char *EXT_PAIRING_TAG = "EXT_PAIRING";
static external_pairing_app_message_e s_external_pairing_state;
uint8_t g_external_pairing_signal_status;

// Queue handle used to manipulate the main queue of events
static QueueHandle_t s_external_pairing_app_queue_handler=NULL;
static TaskHandle_t s_external_pairing_task_handler = NULL;

/**
 * ESP32 timer configuration passed to esp_timer_create.
 */
const esp_timer_create_args_t external_pairing_req_time_out_args = {
        .callback = &extenal_pairing_req_time_out_callback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "expairTimeOut"
};

esp_timer_handle_t m_external_pairing_timer_Hanlder;



static void external_paring_req(){

   char *xbuffer;
   int outString;
   char *controlId;
   controlId = CtrlMngrGetDeviceSrn();
   cJSON *root;
   char *out;
   ControllerDeviceInfo_t *info;
   info = CtrlMngrControlInfo();
   char ip[IP4ADDR_STRLEN_MAX];

   ESP_LOGW(EXT_PAIRING_TAG,"external pairing request");

   esp_netif_ip_info_t ip_info;
   ESP_ERROR_CHECK(esp_netif_get_ip_info(gEspNetIfSta, &ip_info));
   esp_ip4addr_ntoa(&ip_info.ip, ip, IP4ADDR_STRLEN_MAX);

   root = cJSON_CreateObject();
   cJSON_AddItemToObject(root, "status", cJSON_CreateString(OK_STRING));
   cJSON_AddItemToObject(root, "msg", cJSON_CreateString(PAIR_REQUEST));
   cJSON_AddItemToObject(root, "controller_id", cJSON_CreateString(controlId));
   cJSON_AddItemToObject(root, "number_of_cells", cJSON_CreateNumber(CtrlMngrGetNumberCellsPaired()));
   cJSON_AddItemToObject(root, "HW", cJSON_CreateString("4"));
   cJSON_AddItemToObject(root, "FW", cJSON_CreateString(info->controller_fw_version));
   cJSON_AddItemToObject(root, "ipAddress", cJSON_CreateString(ip));


   out = cJSON_PrintUnformatted(root);
   outString = asprintf(&xbuffer,"%s",out);
   UartTransmitMessage((uint8_t *)xbuffer, outString, UART_NUM_EXTERNAL);

   cJSON_free(out);
   cJSON_Delete(root);
   free(xbuffer);
}

void resume_external_pairing_task(){
    if ( eTaskGetState(s_external_pairing_task_handler) == eSuspended ){
        vTaskResume(s_external_pairing_task_handler);
        ESP_LOGW(EXT_PAIRING_TAG,"Resume s_external_pairing_task_handler.");
    }
}


/*
 * Function     : external_pairing_app_task
 * Description  : external_pairing_app_task
 * Parameters   :
 * Returns      :
 */
void external_pairing_app_task(void *pvParameters){

    external_pairing_app_queue_message_t msg;
    ESP_ERROR_CHECK(esp_timer_create(&external_pairing_req_time_out_args, &m_external_pairing_timer_Hanlder));

    external_pairing_app_send_message(EXTERNAL_PAIRING_DISABLE);

    for (;;){

        if (xQueueReceive(s_external_pairing_app_queue_handler, &msg, portMAX_DELAY)){

            switch (msg.msgID){

                case EXTERNAL_PAIRING_DISABLE:
                    g_external_pairing_signal_status &= EXTERNAL_PAIRING_SIGNAL_IDLE;
                    ESP_LOGI(EXT_PAIRING_TAG,"Suspending s_external_pairing_task_handler. g_external_pairing_signal_status = %d",g_external_pairing_signal_status);
                    vTaskSuspend(s_external_pairing_task_handler);
                    break;

                case EXTERNAL_PAIRING_DETECTED:

                    if ((g_external_pairing_signal_status & EXTERNAL_PAIRING_START) == EXTERNAL_PAIRING_START){
                        // Needs to received both the command and the poll in signal before it actually start external pairing.
                        external_pairing_app_send_message(EXTERNAL_PAIRING_STARTED);

                    } else if ((g_external_pairing_signal_status & EXTERNAL_PAIRING_CMD_RECEIVE) == EXTERNAL_PAIRING_CMD_RECEIVE ){

                        ESP_LOGW(EXT_PAIRING_TAG,"External command received. Waiting for POLL IN SIGNAL. g_external_pairing_signal_status = %d",g_external_pairing_signal_status);
                        if(esp_timer_is_active(m_external_pairing_timer_Hanlder)){
                            ESP_ERROR_CHECK(esp_timer_stop(m_external_pairing_timer_Hanlder));
                        }

                        external_pairing_app_send_message(EXTERNAL_PAIRING_WAITING_POLL_IN);

                    } else if ((g_external_pairing_signal_status & EXTERNAL_PAIRING_SIGNAL_DETECTED) == EXTERNAL_PAIRING_SIGNAL_DETECTED ){

                        ESP_LOGW(EXT_PAIRING_TAG,"POLL-IN SIGNAL received. Wait for external command. g_external_pairing_signal_status = %d",g_external_pairing_signal_status);
                        if(esp_timer_is_active(m_external_pairing_timer_Hanlder)){
                            ESP_ERROR_CHECK(esp_timer_stop(m_external_pairing_timer_Hanlder));
                        }
                        external_pairing_app_send_message(EXTERNAL_PAIRING_WAITING_COMMAND);

                    } else {
                        ESP_LOGE(EXT_PAIRING_TAG, "Pairing of BPU and controller module not successful");
                    }
                    break;

                case EXTERNAL_PAIRING_WAITING_POLL_IN:
                    ESP_ERROR_CHECK(esp_timer_start_once(m_external_pairing_timer_Hanlder, EXTDEVICE_PAIRING_REQ_TIMEOUT));
                    break;

                case EXTERNAL_PAIRING_WAITING_COMMAND:
                    ESP_ERROR_CHECK(esp_timer_start_once(m_external_pairing_timer_Hanlder, EXTDEVICE_PAIRING_REQ_TIMEOUT));
                    break;

                case EXTERNAL_PAIRING_STARTED:
                    g_external_pairing_signal_status &= EXTERNAL_PAIRING_SIGNAL_IDLE;
                    ESP_LOGW(EXT_PAIRING_TAG,"External pairing started. Requesting pairing to external device. g_external_pairing_signal_status = %d",g_external_pairing_signal_status);
                    // Send Pairing request to External Device.
                    external_paring_req();
                    external_pairing_app_send_message(EXTERNAL_PAIRING_WAIT_ACK);
                    break;

                case EXTERNAL_PAIRING_WAIT_ACK:
                    ESP_LOGW(EXT_PAIRING_TAG,"Waiting for pairing acknowledgment from external device.");
                    if(esp_timer_is_active(m_external_pairing_timer_Hanlder)){
                        ESP_ERROR_CHECK(esp_timer_stop(m_external_pairing_timer_Hanlder));
                    }
                    ESP_ERROR_CHECK(esp_timer_start_once(m_external_pairing_timer_Hanlder, EXTDEVICE_PAIRING_REQ_TIMEOUT));
                    break;

                case EXTERNAL_PAIRING_ACK:
                    ESP_LOGW(EXT_PAIRING_TAG,"Received External Pairing Ack. Sending signal POLL_OUT to next controller.");

                    if(esp_timer_is_active(m_external_pairing_timer_Hanlder)){
                        ESP_ERROR_CHECK(esp_timer_stop(m_external_pairing_timer_Hanlder));
                    }
                    // Set signal to the next controller. POLL OUT HIGH.
                    POLL_OUT_SIGNAL();
                    ESP_LOGW(EXT_PAIRING_TAG,"External pairing successful.");
                    external_pairing_app_send_message(EXTERNAL_PAIRING_DISABLE);
                    break;

                default:
                    ESP_LOGW(EXT_PAIRING_TAG,"Invalid external pairing message.");
                    external_pairing_app_send_message(EXTERNAL_PAIRING_DISABLE);
                    break;
            }
        }
    }
}

/*
 * Function     : extenal_pairing_req_time_out_callback
 * Description  : Call back timeout
 * Parameters   :
 * Returns      :
 */
void extenal_pairing_req_time_out_callback(void *arg)
{
    g_external_pairing_signal_status &= EXTERNAL_PAIRING_SIGNAL_IDLE;
    ESP_LOGW(EXT_PAIRING_TAG,"External pairing time out. g_external_pairing_signal_status = %d",g_external_pairing_signal_status);
    external_pairing_app_send_message(EXTERNAL_PAIRING_DISABLE);
}

/*
 * Function     : GetExtDevPairingStatus
 * Description  : GetExtDevPairingStatus
 * Parameters   :
 * Returns      :
 */
external_pairing_app_message_e get_external_pairing_state(){
    return s_external_pairing_state;
}

/*
 * Function     : external_pairing_app_send_message
 * Description  : Send message to the queue
 * Parameters   :
 * Returns      :
 */
BaseType_t external_pairing_app_send_message(external_pairing_app_message_e msgID)
{
    external_pairing_app_queue_message_t msg;
    msg.msgID = msgID;
    s_external_pairing_state = msg.msgID;
    return xQueueSend(s_external_pairing_app_queue_handler, &msg, portMAX_DELAY);
}

/*
 * Function     : ExternalPairingProcessInit
 * Description  : ExternalPairingProcessInit
 * Parameters   :
 * Returns      :
 */
void external_pairing_init(){
    esp_log_level_set(EXT_PAIRING_TAG, ESP_LOG_INFO);
    ESP_LOGI(EXT_PAIRING_TAG,"ExternalPairingProcessInit");
    s_external_pairing_state = EXTERNAL_PAIRING_DISABLE;
    s_external_pairing_app_queue_handler = xQueueCreate(5,sizeof(external_pairing_app_queue_message_t));
    xTaskCreatePinnedToCore(&external_pairing_app_task, "ext_pair_app_task", 4096, NULL, 2, &s_external_pairing_task_handler, 0);
}

