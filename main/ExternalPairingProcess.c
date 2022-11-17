/*
 * ExternalPairingProcess.c
 *
 *  Created on: 12 Oct 2022
 *      Author: Marc.Lozarita
 */

#include "esp_log.h"
#include <stdbool.h>

#include "ControlManager.h"
#include "ExternalPairingProcess.h"

#define EXTDEVICE_PAIRING_REQ_TIMEOUT                      200

static const char *EXTDEV_PAIRING_TAG = "EXT_DEV_PAIRING";
Def_ExtDev_PairingStates_e m_ExtDevPairingState;
uint8_t m_ExtDevPairingReqTimer = 0;
uint8_t m_ExternalDevicePairingStatus = 0;


static bool ExtDevParingReq(){

   char *xbuffer;
   int outString;
   char *controlId;
   controlId = CtrlMngrGetDeviceSrn();

   outString = asprintf(&xbuffer,"{\"status\":\"ok\",\"msg\":\"pair_request\",\"controller_id\":\"%s\",\"number_of_cells\":\"%d\",\"HW\":\"3\",\"FW\":\"1\"}\r\n",
                             controlId,
                             CtrlMngrGetNumberCellsPaired());

   UartTransmitMessage((uint8_t *)xbuffer, outString, OK_TRANSMIT_MSG, UART_NUM_EXTERNAL_DEVICE);
   return true;
}
/*
 * Function     : ExternalPairingProcessInit
 * Description  : ExternalPairingProcessInit
 * Parameters   :
 * Returns      :
 */
void ExternalPairingProcessInit(){
    esp_log_level_set(EXTDEV_PAIRING_TAG, ESP_LOG_INFO);
    ESP_LOGW(EXTDEV_PAIRING_TAG,"ExternalPairingProcessInit");
    m_ExtDevPairingState = EXT_DEVICE_PAIRING_DISABLE;
    //TODO: set the GPIO signals to LOW both for POLL_IN and POLL_OUT.
}

/*
 * Function     : ExtDevPairingProcessOp
 * Description  : ExtDevPairingProcessOp
 * Parameters   :
 * Returns      :
 */
void ExtDevPairingProcessOp(){

    switch (m_ExtDevPairingState){

    case EXT_DEVICE_PAIRING_DISABLE:
        m_ExtDevPairingReqTimer = 0;
        m_ExternalDevicePairingStatus = 0;

        break;

    case EXT_DEVICE_PAIRING_SIGNAL_DETECTED:
        ESP_LOGW(EXTDEV_PAIRING_TAG,"EXT Device pairing waiting for pairing command.");
        m_ExternalDevicePairingStatus |= EXT_DEVICE_PAIRING_SIGNAL_DETECTED;

        if (m_ExternalDevicePairingStatus == EXT_DEVICE_PAIRING_STARTED){
            SetExtDevPairingStatus(EXT_DEVICE_PAIRING_STARTED);
            break;
        }

        if (m_ExtDevPairingReqTimer > EXTDEVICE_PAIRING_REQ_TIMEOUT){
            ESP_LOGW(EXTDEV_PAIRING_TAG,"POLL IN interrupt not received.");
            SetExtDevPairingStatus(EXT_DEVICE_PAIRING_DISABLE);
        } else {
            m_ExtDevPairingReqTimer++;
        }
        break;

    case EXT_DEVICE_PAIRING_TEST:
        ESP_LOGW(EXTDEV_PAIRING_TAG,"EXT Device pairing waiting for button pressed. ");
        m_ExternalDevicePairingStatus |= EXT_DEVICE_PAIRING_TEST;

        if (m_ExternalDevicePairingStatus == EXT_DEVICE_PAIRING_STARTED){
            SetExtDevPairingStatus(EXT_DEVICE_PAIRING_STARTED);
            break;
        }

        if (m_ExtDevPairingReqTimer > EXTDEVICE_PAIRING_REQ_TIMEOUT){
            ESP_LOGW(EXTDEV_PAIRING_TAG,"xdy command not received.");
            SetExtDevPairingStatus(EXT_DEVICE_PAIRING_DISABLE);
        } else {
            m_ExtDevPairingReqTimer++;
        }
        break;

    case EXT_DEVICE_PAIRING_STARTED:
        ESP_LOGW(EXTDEV_PAIRING_TAG,"EXT Device pairing started.");
        // Send Pairing request to External Device.
        if (ExtDevParingReq()){
            m_ExtDevPairingState = EXT_DEVICE_PAIRING_WAIT_ACK;
        }else{
            m_ExtDevPairingState = EXT_DEVICE_PAIRING_COMPLETED;
        }
        break;

    case EXT_DEVICE_PAIRING_WAIT_ACK:
        if (m_ExtDevPairingReqTimer > EXTDEVICE_PAIRING_REQ_TIMEOUT){
            ESP_LOGW(EXTDEV_PAIRING_TAG,"Pairing ack timeout from the external device. Perform pairing again.");
            m_ExtDevPairingState = EXT_DEVICE_PAIRING_COMPLETED;
        }else{
            ESP_LOGW(EXTDEV_PAIRING_TAG,"Waiting for External device acknowledgment");
            m_ExtDevPairingReqTimer++;
        }
        break;

    case EXT_DEVICE_PAIRING_ACK:
        ESP_LOGW(EXTDEV_PAIRING_TAG,"Received External Pairing Ack. Sending signal POLL_OUT.");
        vTaskDelay(500/portTICK_PERIOD_MS);
        // Set signal to the next controller. POLL OUT HIGH.
        POLL_OUT_SIGNAL();
        m_ExtDevPairingState = EXT_DEVICE_PAIRING_COMPLETED;
        break;

    case EXT_DEVICE_PAIRING_COMPLETED:
    default:
        ESP_LOGW(EXTDEV_PAIRING_TAG,"Pairing for this controller id is completed.%s",CtrlMngrGetDeviceSrn());
        m_ExtDevPairingState = EXT_DEVICE_PAIRING_DISABLE;
        break;

    }
}



/*
 * Function     : GetExtDevPairingStatus
 * Description  : GetExtDevPairingStatus
 * Parameters   :
 * Returns      :
 */
Def_ExtDev_PairingStates_e GetExtDevPairingStatus(){
    return m_ExtDevPairingState;
}

/*
 * Function     : SetExtDevPairingStatus
 * Description  : SetExtDevPairingStatus
 * Parameters   :
 * Returns      :
 */
void SetExtDevPairingStatus(Def_ExtDev_PairingStates_e pairstatus){
    m_ExtDevPairingState = pairstatus;
}
