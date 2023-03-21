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


#define EXTDEVICE_PAIRING_REQ_TIMEOUT                      5000000 // microseconds

static const char *EXT_PAIRING_TAG = "EXT_PAIRING";
external_pairing_app_message_e m_ExtDevPairingState;
uint8_t g_ExternalDevicePairingStatus = 0;

// Queue handle used to manipulate the main queue of events
static QueueHandle_t s_external_pairing_app_queue_handler;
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

//   outString = asprintf(&xbuffer,"{\"status\":\"ok\",\"msg\":\"pair_request\",\"controller_id\":\"%s\",\"number_of_cells\":\"%d\",\"HW\":\"3\",\"FW\":\"1\"}",
//                             controlId,
//                             CtrlMngrGetNumberCellsPaired());
//
//   UartTransmitMessage((uint8_t *)xbuffer, outString, UART_NUM_EXTERNAL_DEVICE);
//   return true;




   ESP_LOGW(EXT_PAIRING_TAG,"external pairing request");

   root = cJSON_CreateObject();
   cJSON_AddItemToObject(root, "status", cJSON_CreateString(OK));
   cJSON_AddItemToObject(root, "msg", cJSON_CreateString(PAIR_REQUEST));
   cJSON_AddItemToObject(root, "controller_id", cJSON_CreateString(controlId));
   cJSON_AddItemToObject(root, "number_of_cells", cJSON_CreateNumber(CtrlMngrGetNumberCellsPaired()));
   cJSON_AddItemToObject(root, "HW", cJSON_CreateString("3"));
   cJSON_AddItemToObject(root, "FW", cJSON_CreateString("1"));

   out = cJSON_PrintUnformatted(root);
   outString = asprintf(&xbuffer,"%s",out);
   UartTransmitMessage((uint8_t *)xbuffer, outString, UART_NUM_EXTERNAL_DEVICE);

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
 * Function     : ExtDevPairingProcessOp
 * Description  : ExtDevPairingProcessOp
 * Parameters   :
 * Returns      :
 */
void external_pairing_app_task(void *pvParameters){

    external_pairing_app_queue_message_t msg;
    ESP_ERROR_CHECK(esp_timer_create(&external_pairing_req_time_out_args, &m_external_pairing_timer_Hanlder));

    external_pairing_app_send_message(EXT_DEVICE_PAIRING_DISABLE);

    for (;;){

        if (xQueueReceive(s_external_pairing_app_queue_handler, &msg, portMAX_DELAY)){

            switch (msg.msgID){

                case EXT_DEVICE_PAIRING_DISABLE:
                    g_ExternalDevicePairingStatus = 0;
                    vTaskSuspend(s_external_pairing_task_handler);
                    break;

                case EXT_DEVICE_PAIRING_DETECTED:

                    if (g_ExternalDevicePairingStatus == EXT_DEVICE_PAIRING_START){
    //                    m_ExtDevPairingState = EXT_DEVICE_PAIRING_STARTED;
                        external_pairing_app_send_message(EXT_DEVICE_PAIRING_STARTED);

                    } else if ( g_ExternalDevicePairingStatus == EXT_DEVICE_CMD_RECEIVE ){

                        ESP_LOGW(EXT_PAIRING_TAG,"xpr command received. Waiting for POLL IN SIGNAL");
                        if(esp_timer_is_active(m_external_pairing_timer_Hanlder)){
                            ESP_ERROR_CHECK(esp_timer_stop(m_external_pairing_timer_Hanlder));
                        }

                        external_pairing_app_send_message(EXT_DEVICE_PAIRING_WAITING_POLL_IN);

    //                    if (m_ExtDevPairingReqTimer > EXTDEVICE_PAIRING_REQ_TIMEOUT){
    //                        ESP_LOGW(EXT_PAIRING_TAG,"Time-out. POL IN SIGNAL not received. State transition to pairing disabled.");
    //                        m_ExtDevPairingState = EXT_DEVICE_PAIRING_DISABLE;
    //
    //                    } else {
    //                        ESP_LOGW(EXT_PAIRING_TAG,"Waiting for POLL IN SIGNAL");
    //                        m_ExtDevPairingReqTimer++;
    //                    }

                    } else if ( g_ExternalDevicePairingStatus == EXT_DEVICE_SIGNAL_DETECTED ){

                        ESP_LOGW(EXT_PAIRING_TAG,"POLL-IN SIGNAL received. Waiting for xpr command");
                        if(esp_timer_is_active(m_external_pairing_timer_Hanlder)){
                            ESP_ERROR_CHECK(esp_timer_stop(m_external_pairing_timer_Hanlder));
                        }
                        external_pairing_app_send_message(EXT_DEVICE_PAIRING_WAITING_COMMAND);

    //                    if (m_ExtDevPairingReqTimer > EXTDEVICE_PAIRING_REQ_TIMEOUT){
    //                        ESP_LOGW(EXT_PAIRING_TAG,"Time-out. xpr command not received. State transition to pairing disabled.");
    //                        m_ExtDevPairingState = EXT_DEVICE_PAIRING_DISABLE;
    //
    //                    } else {
    //                        ESP_LOGW(EXT_PAIRING_TAG,"Waiting for xpr command");
    //                        m_ExtDevPairingReqTimer++;
    //                    }

                    } else {
                        ESP_LOGE(EXT_PAIRING_TAG, "Pairing of BPU and controller module not successful");
                        external_pairing_app_send_message(EXT_DEVICE_PAIRING_DISABLE);
                    }
                    break;

                case EXT_DEVICE_PAIRING_WAITING_POLL_IN:
                    ESP_ERROR_CHECK(esp_timer_start_once(m_external_pairing_timer_Hanlder, EXTDEVICE_PAIRING_REQ_TIMEOUT));
                    break;

                case EXT_DEVICE_PAIRING_WAITING_COMMAND:
                    ESP_ERROR_CHECK(esp_timer_start_once(m_external_pairing_timer_Hanlder, EXTDEVICE_PAIRING_REQ_TIMEOUT));
                    break;

                case EXT_DEVICE_PAIRING_STARTED:
                    ESP_LOGW(EXT_PAIRING_TAG,"EXT Device pairing started.");
                    // Send Pairing request to External Device.
                    external_paring_req();
    //                    m_ExtDevPairingState = EXT_DEVICE_PAIRING_WAIT_ACK;
                    external_pairing_app_send_message(EXT_DEVICE_PAIRING_WAIT_ACK);
                    break;

                case EXT_DEVICE_PAIRING_WAIT_ACK:
                    ESP_LOGW(EXT_PAIRING_TAG,"Waiting for pairing acknowledgment from external device.");
                    ESP_ERROR_CHECK(esp_timer_start_once(m_external_pairing_timer_Hanlder, EXTDEVICE_PAIRING_REQ_TIMEOUT));
    //                if (m_ExtDevPairingReqTimer > EXTDEVICE_PAIRING_REQ_TIMEOUT){
    //                    ESP_LOGW(EXT_PAIRING_TAG,"Pairing ack timeout from the external device. Perform pairing again.");
    //                    m_ExtDevPairingState = EXT_DEVICE_PAIRING_COMPLETED;
    //                }else{
    //                    ESP_LOGW(EXT_PAIRING_TAG,"Waiting for External device acknowledgment");
    //                    m_ExtDevPairingReqTimer++;
    //                }
                    break;

                case EXT_DEVICE_PAIRING_ACK:
                    ESP_LOGW(EXT_PAIRING_TAG,"Received External Pairing Ack. Sending signal POLL_OUT to next controller.");
                    ESP_ERROR_CHECK(esp_timer_stop(m_external_pairing_timer_Hanlder));
                    vTaskDelay(500/portTICK_PERIOD_MS);
                    // Set signal to the next controller. POLL OUT HIGH.
                    POLL_OUT_SIGNAL();
    //                m_ExtDevPairingState = EXT_DEVICE_PAIRING_COMPLETED;
                    ESP_LOGW(EXT_PAIRING_TAG,"External pairing successful.");
                    external_pairing_app_send_message(EXT_DEVICE_PAIRING_DISABLE);
                    break;

                default:
                    ESP_LOGW(EXT_PAIRING_TAG,"Pairing for this controller id is completed.%s",CtrlMngrGetDeviceSrn());
    //                m_ExtDevPairingState = EXT_DEVICE_PAIRING_DISABLE;
                    external_pairing_app_send_message(EXT_DEVICE_PAIRING_DISABLE);
                    break;
            }
        }
    }
}

void extenal_pairing_req_time_out_callback(void *arg)
{
    ESP_LOGW(EXT_PAIRING_TAG,"External pairing time out.");
    external_pairing_app_send_message(EXT_DEVICE_PAIRING_DISABLE);
}



/*
 * Function     : GetExtDevPairingStatus
 * Description  : GetExtDevPairingStatus
 * Parameters   :
 * Returns      :
 */
external_pairing_app_message_e GetExtDevPairingStatus(){
    return m_ExtDevPairingState;
}

/*
 * Function     : SetExtDevPairingStatus
 * Description  : SetExtDevPairingStatus
 * Parameters   :
 * Returns      :
 */
//void SetExtDevPairingStatus(external_pairing_app_message_e pairstatus){
//    m_ExtDevPairingState = pairstatus;
//}

BaseType_t external_pairing_app_send_message(external_pairing_app_message_e msgID)
{
    external_pairing_app_queue_message_t msg;
    msg.msgID = msgID;
    m_ExtDevPairingState = msgID;
    return xQueueSend(s_external_pairing_app_queue_handler, &msg, portMAX_DELAY);
}




/*
 * Function     : ExternalPairingProcessInit
 * Description  : ExternalPairingProcessInit
 * Parameters   :
 * Returns      :
 */
void ExternalPairingProcessInit(){
    esp_log_level_set(EXT_PAIRING_TAG, ESP_LOG_INFO);
    ESP_LOGW(EXT_PAIRING_TAG,"ExternalPairingProcessInit");
    m_ExtDevPairingState = EXT_DEVICE_PAIRING_DISABLE;
    s_external_pairing_app_queue_handler = xQueueCreate(5,sizeof(external_pairing_app_queue_message_t));
    xTaskCreatePinnedToCore(&external_pairing_app_task, "ext_pair_app_task", 4096, NULL, 2, &s_external_pairing_task_handler, 0);

    //TODO: set the GPIO signals to LOW both for POLL_IN and POLL_OUT.
}

