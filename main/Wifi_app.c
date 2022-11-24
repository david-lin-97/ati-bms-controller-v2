/*
 * wifi_app.c
 *
 *  Created on: 23 Aug 2022
 *      Author: Marc.Lozarita
 */

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "lwip/netdb.h"

#include "wifi_app.h"
#include "tasks_common.h"
#include "Http.h"
#include "tasks_common.h"
#include "app_nvs.h"
#include "ControlManager.h"
#include "Flash.h"

#define STATIC_IP_ADDRESS_SETTINGS               1

//#define STATIC_IP_ADDR                "192.168.0.174"
//#define STATIC_NETMASK_ADDR           "255.255.255.0"
//#define STATIC_GW_ADDR                "192.168.0.1"
//#define MAIN_DNS_SERVER               STATIC_GW_ADDR
//#define BACKUP_DNS_SERVER             "0.0.0.0"

//static char *staticMainDnsServer;
//static char *m_staticIp = "192.168.0.174";
//static char *m_staticNetMask = "255.255.255.0";
//static char *m_staticGateway =  "192.168.0.1";
//static char *m_staticBackupDnsServer = "0.0.0.0";



// Tag used for ESP serial console messages
static const char TAG [] = "wifi_app";

// Used for returning the WiFi configuration
static wifi_config_t *wifi_config = NULL;
static wifi_static_ip_settings_t *m_wifi_static_ip_settings = NULL;

static bool m_StaticIpFlag = false; // TODO: Default is static ip address. This should be saved to nvs.

// Used to track the number for retries when a connection attempt fails
static int g_retry_number;

/**
 * Wifi application event group handle and status bits
 */
static EventGroupHandle_t wifi_app_event_group;
const int WIFI_APP_CONNECTING_USING_SAVED_CREDS_BIT         = BIT0;
const int WIFI_APP_CONNECTING_FROM_HTTP_SERVER_BIT          = BIT1;
const int WIFI_APP_USER_REQUESTED_STA_DISCONNECT_BIT        = BIT2;

// Queue handle used to manipulate the main queue of events
static QueueHandle_t wifi_app_queue_handle;

// netif objects for the station and access point
esp_netif_t* esp_netif_sta = NULL;
esp_netif_t* esp_netif_ap  = NULL;


static esp_err_t set_dns_server(esp_netif_t *netif, uint32_t addr, esp_netif_dns_type_t type)
{
    if (addr && (addr != IPADDR_NONE)) {
        esp_netif_dns_info_t dns;
        dns.ip.u_addr.ip4.addr = addr;
        dns.ip.type = IPADDR_TYPE_V4;
        ESP_ERROR_CHECK(esp_netif_set_dns_info(netif, type, &dns));
    }
    return ESP_OK;
}

wifi_static_ip_settings_t *wifi_app_get_wifi_static_ip(void)
{
    return m_wifi_static_ip_settings;
}

static void set_static_ip(esp_netif_t *netif)
{
    char *staticMainDnsServer;
    const char *staticBackupDnsServer = "0.0.0.0";

    wifi_static_ip_settings_t *staticIpSettings;
    staticIpSettings = wifi_app_get_wifi_static_ip();

    asprintf(&staticMainDnsServer, "%s", staticIpSettings->m_staticGateway);

    if (esp_netif_dhcpc_stop(netif) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to stop dhcp client");
        return;
    }
    esp_netif_ip_info_t ip;
    memset(&ip, 0 , sizeof(esp_netif_ip_info_t));
    ip.ip.addr = ipaddr_addr(staticIpSettings->m_staticIp);
    ip.netmask.addr = ipaddr_addr(staticIpSettings->m_staticNetMask);
    ip.gw.addr = ipaddr_addr(staticIpSettings->m_staticGateway);
    if (esp_netif_set_ip_info(netif, &ip) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set ip info");
        return;
    }
    ESP_LOGW(TAG, "Success to set static ip: %s, netmask: %s, gw: %s", staticIpSettings->m_staticIp, staticIpSettings->m_staticNetMask, staticIpSettings->m_staticGateway);
    ESP_ERROR_CHECK(set_dns_server(netif, ipaddr_addr(staticMainDnsServer), ESP_NETIF_DNS_MAIN));
    ESP_ERROR_CHECK(set_dns_server(netif, ipaddr_addr(staticBackupDnsServer), ESP_NETIF_DNS_BACKUP));

    free(staticMainDnsServer);
}

/**
 * WiFi SetReceivedStaticIp event handler
 * @param staticIp static ip address
 * @param staticnetmask, static netmask
 * @param staticGatewayevent_id,static gateway
 */
void SetReceivedStaticIp(char *staticIp, char *staticNetMask, char *staticGateway)
{
    ESP_LOGW(TAG,"SetReceivedStaticIp");

    wifi_static_ip_settings_t *staticIpSettings = wifi_app_get_wifi_static_ip();

    memcpy(staticIpSettings->m_staticIp,staticIp,strlen(staticIp));
    memcpy(staticIpSettings->m_staticNetMask,staticNetMask,strlen(staticNetMask));
    memcpy(staticIpSettings->m_staticGateway,staticGateway,strlen(staticGateway));

    ESP_LOGW(TAG,"Received staticIp: %s, staticNetMask: %s, staticGateway: %s",staticIpSettings->m_staticIp,staticIpSettings->m_staticNetMask,staticIpSettings->m_staticGateway);

}

void SetStaticIpFlag(bool set)
{
    m_StaticIpFlag = set;
    FlashWrite(m_NVM_KeyString[NVM_STATIC_IP_SETTING_FLAG],m_StaticIpFlag);
}

bool GetStaticIpFlag()
{
    return m_StaticIpFlag;
}

/**
 * WiFi application event handler
 * @param arg data, aside from event data, that is passed to the handler when it is called
 * @param event_base the base id of the event to register the handler for
 * @param event_id the id fo the event to register the handler for
 * @param event_data event data
 */
static void wifi_app_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT)
    {
        switch (event_id)
        {
            case WIFI_EVENT_AP_START:
                ESP_LOGW(TAG, "WIFI_EVENT_AP_START");
                break;

            case WIFI_EVENT_AP_STOP:
                ESP_LOGW(TAG, "WIFI_EVENT_AP_STOP");
                break;

            case WIFI_EVENT_AP_STACONNECTED:
                ESP_LOGW(TAG, "WIFI_EVENT_AP_STACONNECTED");

                break;

            case WIFI_EVENT_AP_STADISCONNECTED:
                ESP_LOGW(TAG, "WIFI_EVENT_AP_STADISCONNECTED");
                break;

            case WIFI_EVENT_STA_START:
                ESP_LOGW(TAG, "WIFI_EVENT_STA_START");
                break;

            case WIFI_EVENT_STA_CONNECTED:
                ESP_LOGW(TAG, "WIFI_EVENT_STA_CONNECTED");
                if (m_StaticIpFlag){
                    ESP_LOGW(TAG, "Configure to be a static ip address.");
                    set_static_ip(esp_netif_sta);
                }
                break;

            case WIFI_EVENT_STA_DISCONNECTED:
                ESP_LOGW(TAG, "WIFI_EVENT_STA_DISCONNECTED");

                wifi_event_sta_disconnected_t *wifi_event_sta_disconnected = (wifi_event_sta_disconnected_t*)malloc(sizeof(wifi_event_sta_disconnected_t));
                *wifi_event_sta_disconnected = *((wifi_event_sta_disconnected_t*)event_data);
                printf("WIFI_EVENT_STA_DISCONNECTED, reason code %d\n", wifi_event_sta_disconnected->reason);

                if (g_retry_number < MAX_CONNECTION_RETRIES)
                {
                    esp_wifi_connect();
                    g_retry_number ++;
                }
                else
                {
                    wifi_app_send_message(WIFI_APP_MSG_STA_DISCONNECTED);
                }
                break;
        }
    }
    else if (event_base == IP_EVENT)
    {
        switch (event_id)
        {
            case IP_EVENT_STA_GOT_IP:
                ESP_LOGW(TAG, "IP_EVENT_STA_GOT_IP");
                wifi_app_send_message(WIFI_APP_MSG_STA_CONNECTED_GOT_IP);
                break;

            case IP_EVENT_AP_STAIPASSIGNED:
                ESP_LOGW(TAG, "IP_EVENT_AP_STAIPASSIGNED");
                break;
            default:
                ESP_LOGW(TAG, "Event ID: %d", event_id);
        }
    }
}

/**
 * Initializes the WiFi application event handler for WiFi and IP events.
 */
static void wifi_app_event_handler_init(void)
{
    // Event loop for the WiFi driver
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Event handler for the connection
    esp_event_handler_instance_t instance_wifi_event;
    esp_event_handler_instance_t instance_ip_event;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_app_event_handler, NULL, &instance_wifi_event));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, ESP_EVENT_ANY_ID, &wifi_app_event_handler, NULL, &instance_ip_event));
}

/**
 * Initializes the TCP stack and default WiFi configuration.
 */
static void wifi_app_default_wifi_init(void)
{
    // Initialize the TCP stack
    ESP_ERROR_CHECK(esp_netif_init());

    // Default WiFi config - operations must be in this order!
    wifi_init_config_t wifi_init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wifi_init_config));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    esp_netif_sta = esp_netif_create_default_wifi_sta();
    esp_netif_ap = esp_netif_create_default_wifi_ap();
}

/**
 * Configures the WiFi access point settings and assigns the static IP to the SoftAP.
 */
static void wifi_app_soft_ap_config(wifi_mode_t wifiMode)
{
    // SoftAP - WiFi access point configuration
    int ssidlen;
    char *ssidCtrlid;
    char *ssid = "SociusAP_";
    char *pass = "password";

    ssidlen = asprintf(&ssidCtrlid,"%s%s",ssid,CtrlMngrGetDeviceSrn());

    wifi_config_t ap_config;

    strcpy((char*)ap_config.ap.ssid, ssidCtrlid);
    strcpy((char*)ap_config.ap.password, pass);

    ap_config.ap.ssid_len = ssidlen;
    ap_config.ap.channel = WIFI_AP_CHANNEL;
    ap_config.ap.ssid_hidden = WIFI_AP_SSID_HIDDEN;
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap_config.ap.max_connection = WIFI_AP_MAX_CONNECTIONS;
    ap_config.ap.beacon_interval = WIFI_AP_BEACON_INTERVAL;

    // Configure DHCP for the AP
    esp_netif_ip_info_t ap_ip_info;
    memset(&ap_ip_info, 0x00, sizeof(ap_ip_info));

    esp_netif_dhcps_stop(esp_netif_ap);                 ///> must call this first
    inet_pton(AF_INET, WIFI_AP_IP, &ap_ip_info.ip);     ///> Assign access point's static IP, GW, and netmask
    inet_pton(AF_INET, WIFI_AP_GATEWAY, &ap_ip_info.gw);
    inet_pton(AF_INET, WIFI_AP_NETMASK, &ap_ip_info.netmask);
    ESP_ERROR_CHECK(esp_netif_set_ip_info(esp_netif_ap, &ap_ip_info));          ///> Statically configure the network interface
    ESP_ERROR_CHECK(esp_netif_dhcps_start(esp_netif_ap));                       ///> Start the AP DHCP server (for connecting stations e.g. your mobile device)

    ESP_ERROR_CHECK(esp_wifi_set_mode(wifiMode));                                ///> Setting the mode as Access Point / Station Mode OR Accesspoint only.
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_AP, &ap_config));           ///> Set our configuration
    ESP_ERROR_CHECK(esp_wifi_set_bandwidth(WIFI_IF_AP, WIFI_AP_BANDWIDTH));     ///> Our default bandwidth 20 MHz
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_STA_POWER_SAVE));                      ///> Power save set to "NONE"

}

/**
 * Connects the ESP32 to an external AP using the updated station configuration
 */
static void wifi_app_connect_sta(void)
{
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, wifi_app_get_wifi_config()));
    ESP_ERROR_CHECK(esp_wifi_connect());
}

/**
 * Main task for the WiFi application
 * @param pvParameters parameter which can be passed to the task
 */
static void wifi_app_task(void *pvParameters)
{
    wifi_app_queue_message_t msg;
    EventBits_t eventBits;
    wifi_mode_t wifiMode;

    // Initialize the event handler
    wifi_app_event_handler_init();

    // Initialize the TCP/IP stack and WiFi config
    wifi_app_default_wifi_init();

    // SoftAP config
    wifi_app_soft_ap_config(WIFI_MODE_APSTA);

    // Start WiFi
    ESP_ERROR_CHECK(esp_wifi_start());

    // Send first event message
    wifi_app_send_message(WIFI_APP_MSG_LOAD_SAVED_CREDENTIALS);

    for (;;)
    {
        if (xQueueReceive(wifi_app_queue_handle, &msg, portMAX_DELAY))
        {
            switch (msg.msgID)
            {

            case WIFI_APP_MSG_LOAD_SAVED_CREDENTIALS:
                    ESP_LOGI(TAG, "WIFI_APP_MSG_LOAD_SAVED_CREDENTIALS");

                    if (app_nvs_load_sta_creds())
                    {
                        ESP_LOGI(TAG, "Loaded station configuration");
                        wifi_app_connect_sta();
                        xEventGroupSetBits(wifi_app_event_group, WIFI_APP_CONNECTING_USING_SAVED_CREDS_BIT);
                    }
                    else
                    {
                        ESP_LOGW(TAG, "Unable to load station configuration.");
                    }

                    // Next, start the web server
                    wifi_app_send_message(WIFI_APP_MSG_START_HTTP_SERVER);

                    break;

                case WIFI_APP_MSG_START_HTTP_SERVER:
                    ESP_LOGW(TAG, "WIFI_APP_MSG_START_HTTP_SERVER");
                    http_init();

                    break;

                case WIFI_APP_MSG_CONNECTING_FROM_HTTP_SERVER:
                    ESP_LOGW(TAG, "WIFI_APP_MSG_CONNECTING_FROM_HTTP_SERVER");

                    xEventGroupSetBits(wifi_app_event_group, WIFI_APP_CONNECTING_FROM_HTTP_SERVER_BIT);

                    // Attempt a connection
                    wifi_app_connect_sta();

                    // Set current number of retries to zero
                    g_retry_number = 0;

                    // Let the HTTP server know about the connection attempt
                    http_server_monitor_send_message(HTTP_MSG_WIFI_CONNECT_INIT);


                    break;

                case WIFI_APP_MSG_STA_CONNECTED_GOT_IP:
                    ESP_LOGW(TAG, "WIFI_APP_MSG_STA_CONNECTED_GOT_IP");
                    http_server_monitor_send_message(HTTP_MSG_WIFI_CONNECT_SUCCESS);

                    eventBits = xEventGroupGetBits(wifi_app_event_group);
                    if (eventBits & WIFI_APP_CONNECTING_USING_SAVED_CREDS_BIT) ///> Save STA creds only if connecting from the http server (not loaded from NVS)
                    {
                        xEventGroupClearBits(wifi_app_event_group, WIFI_APP_CONNECTING_USING_SAVED_CREDS_BIT); ///> Clear the bits, in case we want to disconnect and reconnect, then start again
                    }
                    else
                    {
                        app_nvs_save_sta_creds();
                    }

                    if (eventBits & WIFI_APP_CONNECTING_FROM_HTTP_SERVER_BIT)
                    {
                        xEventGroupClearBits(wifi_app_event_group, WIFI_APP_CONNECTING_FROM_HTTP_SERVER_BIT);
                    }

                    break;

                case WIFI_APP_MSG_USER_REQUESTED_STA_DISCONNECT:
                    ESP_LOGI(TAG, "WIFI_APP_MSG_USER_REQUESTED_STA_DISCONNECT");

                    xEventGroupSetBits(wifi_app_event_group, WIFI_APP_USER_REQUESTED_STA_DISCONNECT_BIT);

                    g_retry_number = MAX_CONNECTION_RETRIES;
                    ESP_ERROR_CHECK(esp_wifi_disconnect());
                    app_nvs_clear_sta_creds();

                    break;

                case WIFI_APP_MSG_STA_DISCONNECTED:
                    ESP_LOGI(TAG, "WIFI_APP_MSG_STA_DISCONNECTED");

                    eventBits = xEventGroupGetBits(wifi_app_event_group);
                    if (eventBits & WIFI_APP_CONNECTING_USING_SAVED_CREDS_BIT)
                    {
                        ESP_LOGI(TAG, "WIFI_APP_MSG_STA_DISCONNECTED: ATTEMPT USING SAVED CREDENTIALS");
                        xEventGroupClearBits(wifi_app_event_group, WIFI_APP_CONNECTING_USING_SAVED_CREDS_BIT);
                        app_nvs_clear_sta_creds();
                    }
                    else if (eventBits & WIFI_APP_CONNECTING_FROM_HTTP_SERVER_BIT)
                    {
                        ESP_LOGI(TAG, "WIFI_APP_MSG_STA_DISCONNECTED: ATTEMPT FROM THE HTTP SERVER");
                        xEventGroupClearBits(wifi_app_event_group, WIFI_APP_CONNECTING_FROM_HTTP_SERVER_BIT);
                        http_server_monitor_send_message(HTTP_MSG_WIFI_CONNECT_FAIL);
                    }
                    else if (eventBits & WIFI_APP_USER_REQUESTED_STA_DISCONNECT_BIT)
                    {
                        ESP_LOGI(TAG, "WIFI_APP_MSG_STA_DISCONNECTED: USER REQUESTED DISCONNECTION");
                        xEventGroupClearBits(wifi_app_event_group, WIFI_APP_USER_REQUESTED_STA_DISCONNECT_BIT);
                        http_server_monitor_send_message(HTTP_MSG_WIFI_USER_DISCONNECT);
                    }
                    else
                    {
                        ESP_LOGI(TAG, "WIFI_APP_MSG_STA_DISCONNECTED: ATTEMPT FAILED, CHECK WIFI ACCESS POINT AVAILABILITY");
                        // Adjust this case to your needs - maybe you want to keep trying to connect...
                    }

                    break;

                case WIFI_APP_MSG_CHECK_WIFI_MODE:
                    ESP_LOGW(TAG, "WIFI_APP_MSG_CHECK_WIFI_MODE");
                    vTaskDelay(2000/portTICK_PERIOD_MS);



                    ESP_ERROR_CHECK(esp_wifi_get_mode(&wifiMode));

                    if (wifiMode == WIFI_MODE_APSTA){
                        ESP_LOGW(TAG, "Disable Access point and retain STA.");
                        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
                        wifi_app_connect_sta();
                    }

                    break;

                case WIFI_APP_MSG_START_AP_FROM_USER_STA_DISCONNECT:
                    ESP_LOGW(TAG, "WIFI_APP_MSG_START_IP_FROM_USER_STA_DISCONNECT");

                    ESP_ERROR_CHECK(esp_wifi_get_mode(&wifiMode));

                    if (wifiMode == WIFI_MODE_STA){
                        ESP_LOGW(TAG, "Starting WIFI_MODE_APSTA");
                        wifi_app_soft_ap_config(WIFI_MODE_APSTA);
                        ESP_ERROR_CHECK(esp_wifi_start());
                    }

                    break;

                default:
                    ESP_LOGE(TAG, "INVALID WEB APP MESSAGE.");
                    break;

            }
        }
    }
}

BaseType_t wifi_app_send_message(wifi_app_message_e msgID)
{
    wifi_app_queue_message_t msg;
    msg.msgID = msgID;
    return xQueueSend(wifi_app_queue_handle, &msg, portMAX_DELAY);
}

wifi_config_t* wifi_app_get_wifi_config(void)
{
    return wifi_config;
}





void wifi_app_start(void)
{
    ESP_LOGW(TAG, "STARTING WIFI APPLICATION");

    // Disable default WiFi logging messages
    esp_log_level_set("wifi", ESP_LOG_NONE);

    // Allocate memory for the wifi configuration
    wifi_config = (wifi_config_t*)malloc(sizeof(wifi_config_t));
    memset(wifi_config, 0x00, sizeof(wifi_config_t));

    // Allocate memory for the static ip settings
    m_wifi_static_ip_settings = (wifi_static_ip_settings_t*)malloc(sizeof(wifi_static_ip_settings_t));
    memset(m_wifi_static_ip_settings, 0x00, sizeof(wifi_static_ip_settings_t));

    // Create message queue
    wifi_app_queue_handle = xQueueCreate(3, sizeof(wifi_app_queue_message_t));

    // Create Wifi application event group
    wifi_app_event_group = xEventGroupCreate();

    // Start the WiFi application task
    xTaskCreatePinnedToCore(&wifi_app_task, "wifi_app_task", WIFI_APP_TASK_STACK_SIZE, NULL, WIFI_APP_TASK_PRIORITY, NULL, WIFI_APP_TASK_CORE_ID);
}
