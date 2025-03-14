/*
 * wifi_app.h
 *
 *  Created on: 23 Aug 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_WIFI_H_
#define MAIN_WIFI_H_

#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/idf_additions.h"

// WiFi application settings
#define WIFI_AP_SSID                "SociusAP"         // AP name
#define WIFI_AP_PASSWORD            "admin"              // AP password
#define WIFI_AP_CHANNEL             1                   // AP channel
#define WIFI_AP_SSID_HIDDEN         0                   // AP visibility
#define WIFI_AP_MAX_CONNECTIONS     5                   // AP max clients
#define WIFI_AP_BEACON_INTERVAL     100                 // AP beacon: 100 milliseconds recommended
#define WIFI_AP_IP                  "192.168.0.1"       // AP default IP
#define WIFI_AP_GATEWAY             "192.168.0.1"       // AP default Gateway (should be the same as the IP)
#define WIFI_AP_NETMASK             "255.255.255.0"     // AP netmask
#define WIFI_AP_BANDWIDTH           WIFI_BW_HT20        // AP bandwidth 20 MHz (40 MHz is the other option)
#define WIFI_STA_POWER_SAVE         WIFI_PS_NONE        // Power save not used
#define MAX_SSID_LENGTH             32                  // IEEE standard maximum
#define MAX_PASSWORD_LENGTH         64                  // IEEE standard maximum
#define MAX_CONNECTION_RETRIES      CONFIG_ESP_MAXIMUM_RETRY      // Retry number on disconnect

// netif object for the Station and Access Point
extern esp_netif_t* gEspNetIfSta;
extern esp_netif_t* mEspNetIfAp;
//extern const int WIFI_APP_MSG_STA_CONNECTED_GOT_IP;
//extern const int WIFI_APP_MSG_USER_REQUESTED_STA_DISCONNECT;

/**
 * Message IDs for the WiFi application task
 * @note Expand this based on your application requirements.
 */
typedef enum wifi_app_message
{
    WIFI_APP_MSG_START_HTTP_SERVER = 0,
    WIFI_APP_MSG_CONNECTING_FROM_HTTP_SERVER,
    WIFI_APP_MSG_STA_CONNECTED_GOT_IP,
    WIFI_APP_MSG_USER_REQUESTED_STA_DISCONNECT,
    WIFI_APP_MSG_LOAD_SAVED_CREDENTIALS,
    WIFI_APP_MSG_STA_DISCONNECTED,
    WIFI_APP_MSG_CHECK_WIFI_MODE,
    WIFI_APP_MSG_START_AP_FROM_USER_STA_DISCONNECT,
} wifi_app_message_e;

/**
 * Structure for the message queue
 * @note Expand this based on application requirements e.g. add another type and parameter as required
 */
typedef struct wifi_app_queue_message
{
    wifi_app_message_e msgID;
} wifi_app_queue_message_t;


typedef struct wifi_static_ip_settings
{
    char m_staticIp[IP4ADDR_STRLEN_MAX];
    char m_staticNetMask[IP4ADDR_STRLEN_MAX];
    char m_staticGateway[IP4ADDR_STRLEN_MAX];

}wifi_static_ip_settings_t;

/**
 * Sends a message to the queue
 * @param msgID message ID from the wifi_app_message_e enum.
 * @return pdTRUE if an item was successfully sent to the queue, otherwise pdFALSE.
 * @note Expand the parameter list based on your requirements e.g. how you've expanded the wifi_app_queue_message_t.
 */
BaseType_t wifi_app_send_message(wifi_app_message_e msgID);

/**
 * Starts the WiFi RTOS task
 */
void wifi_app_start(void);

/**
 * Gets the wifi configuration
 */
wifi_config_t* wifi_app_get_wifi_config(void);

void SetReceivedStaticIp(char *staticIp, char *staticNetMask, char *staticGateway);
wifi_static_ip_settings_t *wifi_app_get_wifi_static_ip(void);
void SetStaticIpFlag(bool set);
bool GetStaticIpFlag();
void enable_net_logging();

EventGroupHandle_t wifi_app_get_event_group(void);

#endif /* MAIN_WIFI_H_ */
