/*
 * Http.h
 *
 *  Created on: 29 Mar 2022
 *      Author: Ryan.Thomas
 */

#ifndef MAIN_HTTP_H_
#define MAIN_HTTP_H_

#include <Wifi.h>

#define UPDATE_PENDING      0
#define UPDATE_SUCCESSFUL   1
#define UPDATE_FAILED       -1

typedef enum http_server_wifi_connect_status
{
    NONE = 0,
    HTTP_WIFI_STATUS_CONNECTING,
    HTTP_WIFI_STATUS_CONNECT_FAILED,
    HTTP_WIFI_STATUS_CONNECT_SUCCESS,
    HTTP_WIFI_STATUS_DISCONNECTED
} http_server_wifi_connect_status_e;

/**
 * Messages for the HTTP monitor
 */
typedef enum http_server_message
{
    HTTP_MSG_WIFI_CONNECT_INIT = 0,
    HTTP_MSG_WIFI_CONNECT_SUCCESS,
    HTTP_MSG_WIFI_CONNECT_FAIL,
    HTTP_MSG_WIFI_USER_DISCONNECT,
    HTTP_MSG_OTA_UPDATE_SUCCESSFUL,
    HTTP_MSG_OTA_UPDATE_FAILED,
} http_server_message_e;

/**
 * user password status
 * Align config.js in case the numbering will be changed in getUserPasswordUpdateStatus()
 */
typedef enum user_password_status
{
    USER_PASSWORD_INIT = 0,
    USER_PASSWORD_INVALID,
    USER_PASSWORD_SAVE_FAILED,
    USER_PASSWORD_SUCCESSFUL
}user_password_status_e;

/**
 * Structure for the message queue
 */
typedef struct http_server_queue_message
{
    http_server_message_e msgID;
} http_server_queue_message_t;

typedef struct {
    char    *username;
    char    *password;
} basic_auth_info_t;


void http_init(void);

/**
 * Starts the HTTP server.
 */
void http_server_start(void);

/**
 * Stops the HTTP server.
 */
void http_server_stop(void);

/**
 * Sends a message to the queue
 * @param msgID message ID from the http_server_message_e enum.
 * @return pdTRUE if an item was successfully sent to the queue, otherwise pdFALSE.
 * @note Expand the parameter list based on your requirements e.g. how you've expanded the http_server_queue_message_t.
 */
BaseType_t http_server_monitor_send_message(http_server_message_e msgID);

/**
 * Timer callback function which calls esp_restart upon successful firmware update.
 */
void http_server_update_reset_callback(void *arg);


#endif /* MAIN_HTTP_H_ */
