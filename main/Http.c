/*
 * Http.c
 *
 *  Created on: 29 Mar 2022
 *      Author: Ryan.Thomas
 */

#include "esp_wifi.h"
#include <esp_event.h>
#include "esp_log.h"
#include <esp_system.h>
#include <nvs_flash.h>
#include <sys/param.h>
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_eth.h"
#include "esp_tls_crypto.h"
#include "esp_http_server.h"

#include "esp_ota_ops.h"
#include "sys/param.h"
#include <cJSON.h>

#include "Http.h"
#include "ProcessCommand.h"
#include "tasksCommon.h"
#include "Adc.h"
#include "CommonStrings.h"
#include "UartPeripherals.h"
#include <Math.h>
#include "app_nvs.h"
#include "esp_timer.h"
#include "inttypes.h"


/* A simple example that demonstrates how to create GET and POST
 * handlers for the web server.
 */

//#define CELLBUFFERTRANSMITSIZE                   30
#define HTTPD_401      "401 UNAUTHORIZED"           /*!< HTTP Response 401 */

#define RS_232          "RS-232"
#define RS_485          "RS-485"

#define PS_EXTERNAL        "External"
#define PS_BPU             "Bpu"
#define PS_BATTERY         "Battery"

#define CS_25AMP           "25-AMP"
#define CS_50AMP           "50-AMP"
#define CS_100AMP          "100-AMP"
#define CS_200AMP          "200-AMP"
#define CS_400AMP          "400-AMP"

#define ENABLE             "Enable"
#define DISABLE            "Disable"
#define ZERO_C_IN_K        273.15
#define ONE_OVER_T0        (1/298.15)
#define ONE_OVER_B         (1/3380.0)

char m_DeviceInfo[55] = "Socius Technology BCM V4 - Serial number: ";


static const char *HTTP_TAG = "HTTP";
// Wifi connect status
static int s_wifi_connect_status = NONE;
// Firmware update status
static int s_fw_update_status = UPDATE_PENDING;
static int s_restart_update_status = UPDATE_PENDING;

// Queue handle used to manipulate the main queue of events
static QueueHandle_t s_http_server_monitor_queue_handle;
// HTTP server monitor task handle
static TaskHandle_t s_task_http_server_monitor = NULL;
extern bool g_ip_event_ap_sta_ip_assigned;
extern uint8_t g_ConfigurationFlag;
/**
 * ESP32 timer configuration passed to esp_timer_create.
 */
const esp_timer_create_args_t update_reset_timer_args = {
        .callback = &http_server_update_reset_callback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "mUpdateReset"
};

esp_timer_handle_t s_update_reset;
static char s_user_name[16];
static char s_user_password[16];
static user_password_status_e s_user_password_status = USER_PASSWORD_INIT;

// Embedded files: JQuery, index.html, app.css, app.js and favicon.ico files
extern const uint8_t jquery_3_3_1_min_js_start[]    asm("_binary_jquery_3_3_1_min_js_start");
extern const uint8_t jquery_3_3_1_min_js_end[]      asm("_binary_jquery_3_3_1_min_js_end");
extern const uint8_t index_html_start[]             asm("_binary_index_html_start");
extern const uint8_t index_html_end[]               asm("_binary_index_html_end");
extern const uint8_t app_css_start[]                asm("_binary_app_css_start");
extern const uint8_t app_css_end[]                  asm("_binary_app_css_end");
extern const uint8_t app_js_start[]                 asm("_binary_app_js_start");
extern const uint8_t app_js_end[]                   asm("_binary_app_js_end");
//extern const uint8_t favicon_ico_start[]            asm("_binary_favicon_ico_start");
//extern const uint8_t favicon_ico_end[]              asm("_binary_favicon_ico_end");
extern const uint8_t config_html_start[]             asm("_binary_config_html_start");
extern const uint8_t config_html_end[]               asm("_binary_config_html_end");
extern const uint8_t config_js_start[]                 asm("_binary_config_js_start");
extern const uint8_t config_js_end[]                   asm("_binary_config_js_end");

// Add these lines with other extern declarations
extern const uint8_t CellPlot_html_start[]             asm("_binary_CellPlot_html_start");
extern const uint8_t CellPlot_html_end[]               asm("_binary_CellPlot_html_end");

extern char *g_http_command_result;

static double convert_to_temperature(double temp){
    double log_res = log(temp/10000);
    double one_over_t = (log_res * (ONE_OVER_B)) + (ONE_OVER_T0);
    return ((1 / one_over_t)- ZERO_C_IN_K);
}

static double convert_to_ntc_resistance(double temp){
    double one_over_t = 1/(temp + ZERO_C_IN_K);
    double log_res = (one_over_t - ONE_OVER_T0) / ONE_OVER_B;
    return (exp(log_res) * 10000);
}

static char *get_serial_type(){
    if (CtrlMngrControlInfo()->serialType){
        return RS_485;
    }else{
        return RS_232;
    }
}

static char *get_power_supply_type(){
    switch ((CtrlMngrControlInfo()->powerSupply))
    {
    case POWER_SUPPLY_BATTERY:
        return PS_BATTERY;
    case POWER_SUPPLY_EXTERNAL:
        return PS_EXTERNAL;
    case POWER_SUPPLY_BPU:
        return PS_BPU;
    default:
        return "Unknown";
        break;
    }
}

/**
 * Checks the g_fw_update_status and creates the fw_update_reset timer if g_fw_update_status is true.
 */
static void http_server_update_reset_timer(void)
{
    if (s_fw_update_status == UPDATE_SUCCESSFUL ||
        s_restart_update_status == UPDATE_SUCCESSFUL ||
        s_user_password_status == USER_PASSWORD_SUCCESSFUL)
    {
        ESP_LOGI(HTTP_TAG, "http_server_update_reset_timer: starting update reset timer");

        cell_data_suspend_task();
        // Give the web page a chance to receive an acknowledge back and initialize the timer
        ESP_ERROR_CHECK(esp_timer_create(&update_reset_timer_args, &s_update_reset));
        ESP_ERROR_CHECK(esp_timer_start_once(s_update_reset, 4000000));
    }
    else
    {
        ESP_LOGW(HTTP_TAG, "http_server_update_reset_timer: unsuccessful");
    }
}

/**
 * HTTP server monitor task used to track events of the HTTP server
 * @param pvParameters parameter which can be passed to the task.
 */
static void http_server_monitor(void *parameter)
{
    http_server_queue_message_t msg;

    for (;;)
    {
        if (xQueueReceive(s_http_server_monitor_queue_handle, &msg, portMAX_DELAY))
        {
            switch (msg.msgID)
            {
                case HTTP_MSG_WIFI_CONNECT_INIT:
                    ESP_LOGI(HTTP_TAG, "HTTP_MSG_WIFI_CONNECT_INIT");
                    s_wifi_connect_status = HTTP_WIFI_STATUS_CONNECTING;

                    break;

                case HTTP_MSG_WIFI_CONNECT_SUCCESS:
                    ESP_LOGI(HTTP_TAG, "HTTP_MSG_WIFI_CONNECT_SUCCESS");
                    s_wifi_connect_status = HTTP_WIFI_STATUS_CONNECT_SUCCESS;


                    // if first time connecting, don't disable yet AP.
                    if (g_ip_event_ap_sta_ip_assigned != true){
                        ESP_LOGI(HTTP_TAG, "Send Message to wifi app to check for the wifi mode.");
                        wifi_app_send_message(WIFI_APP_MSG_CHECK_WIFI_MODE);
                    }else{
                        g_ip_event_ap_sta_ip_assigned = false;
                    }


                    break;

                case HTTP_MSG_WIFI_CONNECT_FAIL:
                    ESP_LOGW(HTTP_TAG, "HTTP_MSG_WIFI_CONNECT_FAIL");
                    s_wifi_connect_status = HTTP_WIFI_STATUS_CONNECT_FAILED;

                    break;

                case HTTP_MSG_WIFI_USER_DISCONNECT:
                    ESP_LOGI(HTTP_TAG, "HTTP_MSG_WIFI_USER_DISCONNECT");
                    s_wifi_connect_status = HTTP_WIFI_STATUS_DISCONNECTED;

                    wifi_app_send_message(WIFI_APP_MSG_START_AP_FROM_USER_STA_DISCONNECT);

                    break;

                case HTTP_MSG_OTA_UPDATE_SUCCESSFUL:
                   ESP_LOGI(HTTP_TAG, "HTTP_MSG_OTA_UPDATE_SUCCESSFUL");
                   s_fw_update_status = UPDATE_SUCCESSFUL;
                   http_server_update_reset_timer();

                   break;

               case HTTP_MSG_OTA_UPDATE_FAILED:
                   ESP_LOGI(HTTP_TAG, "HTTP_MSG_OTA_UPDATE_FAILED");
                   s_fw_update_status = UPDATE_FAILED;

                   break;

                default:
                    ESP_LOGE(HTTP_TAG, "INVALID HTTP MSG");
                    break;
            }
        }
    }
}


static char *http_auth_basic(const char *username, const char *password)
{
    int out;
    char *user_info = NULL;
    char *digest = NULL;
    size_t n = 0;
    asprintf(&user_info, "%s:%s", username, password);
    if (!user_info) {
        ESP_LOGE(HTTP_TAG, "No enough memory for user information");
        return NULL;
    }
    esp_crypto_base64_encode(NULL, 0, &n, (const unsigned char *)user_info, strlen(user_info));

    /* 6: The length of the "Basic " string
     * n: Number of bytes for a base64 encode format
     * 1: Number of bytes for a reserved which be used to fill zero
    */
    digest = calloc(1, 6 + n + 1);
    if (digest) {
        strcpy(digest, "Basic ");
        esp_crypto_base64_encode((unsigned char *)digest + 6, n, (size_t *)&out, (const unsigned char *)user_info, strlen(user_info));
    }
    free(user_info);
    return digest;
}

static esp_err_t checkAuthentication(httpd_req_t *req){
    char*  buf;
    size_t buf_len;
    basic_auth_info_t *basic_auth_info = req->user_ctx;
    ESP_LOGI(HTTP_TAG, "Check Authorization:");

    buf_len = httpd_req_get_hdr_value_len(req, "Authorization") + 1;
    if (buf_len > 1) {
        buf = calloc(1, buf_len);
        if (!buf) {
            ESP_LOGE(HTTP_TAG, "No enough memory for basic authorization");
            return ESP_FAIL;
        }

        if (httpd_req_get_hdr_value_str(req, "Authorization", buf, buf_len) == ESP_OK) {
            ESP_LOGI(HTTP_TAG, "Received Authorization: %s", buf);
        } else {
            ESP_LOGE(HTTP_TAG, "No auth value received");
        }

        char *auth_credentials = http_auth_basic(basic_auth_info->username, basic_auth_info->password);
        if (!auth_credentials) {
            ESP_LOGE(HTTP_TAG, "No enough memory for basic authorization credentials");
            free(buf);
            return ESP_ERR_NO_MEM;
        }

        if (strncmp(auth_credentials, buf, buf_len)) {
            ESP_LOGE(HTTP_TAG, "Not authenticated");
            httpd_resp_set_status(req, HTTPD_401);
            httpd_resp_set_type(req, "application/json");
            httpd_resp_set_hdr(req, "Connection", "keep-alive");
            httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"Hello\"");
            httpd_resp_send(req, NULL, 0);
            free(buf);
            free(auth_credentials);
            return ESP_FAIL;
        } else {
            ESP_LOGI(HTTP_TAG, "Authenticated!");
            httpd_resp_set_status(req, HTTPD_200);
            httpd_resp_set_type(req, "application/json");
            httpd_resp_set_hdr(req, "Connection", "keep-alive");
            free(buf);
            free(auth_credentials);
            return ESP_OK;
        }
    } else {
        ESP_LOGE(HTTP_TAG, "No auth header received");
        httpd_resp_set_status(req, HTTPD_401);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_set_hdr(req, "Connection", "keep-alive");
        httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"Hello\"");
        httpd_resp_send(req, NULL, 0);
        return ESP_FAIL;
    }
}

/* An HTTP POST handler */
static esp_err_t post_handler(httpd_req_t *req)
{
    if (checkAuthentication(req) == ESP_OK) {
        /* Read URL query string length and allocate memory for length + 1,
        * extra byte for null termination */
        size_t buf_len;
        char *querybuf;
        char *commandLine;
        char *cmd_result;
        char *key;
        char value[13];
        int out_string;

        buf_len = httpd_req_get_url_query_len(req) + 1;
        ESP_LOGI(HTTP_TAG, "Query length => %d", buf_len);

        if (buf_len > 1) {
            querybuf = malloc(buf_len);
            if (httpd_req_get_url_query_str(req, querybuf, buf_len) == ESP_OK)
            {
                ESP_LOGI(HTTP_TAG, "Found URL query => %s", querybuf);
                char command[4];
                httpd_query_key_value(querybuf, "command", command, sizeof(command));
                asprintf(&commandLine,"%s", command);



                int i = 1;
                asprintf(&key,"param%d", i);
                ESP_LOGI(HTTP_TAG, "value length: %d", sizeof(value));

                while (httpd_query_key_value(querybuf, key, value, sizeof(value)) == ESP_OK) {
                    ESP_LOGI(HTTP_TAG, "Key: %s Value: %s", key, value);
                    i++;
                    free(key);
                    asprintf(&key,"param%d", i);
                    strcat(commandLine, " ");
                    strcat(commandLine, value);
                }
                //ESP_LOGI(HTTP_TAG, "%s\n", commandLine);

                ProcessCommandLine(commandLine);
                ESP_LOGD(HTTP_TAG, "Command Result = %s", g_http_command_result);
                out_string = asprintf(&cmd_result, "%s\r\n",g_http_command_result);

                httpd_resp_send(req, cmd_result, strlen(cmd_result));
            }
            free(querybuf);
            free(cmd_result);
            free(commandLine);
            free(key);
        }
        return ESP_OK;

    }
    else {
        return ESP_FAIL;
    }
}

static httpd_uri_t api = {
    .uri       = "/api",
    .method    = HTTP_POST,
    .handler   = post_handler,
//    .user_ctx  = NULL
};

/* An HTTP GET Device info handler */
static esp_err_t get_device_handler(httpd_req_t *req)
{
    if (checkAuthentication(req) == ESP_OK) {
        httpd_resp_send(req, m_DeviceInfo, strlen(m_DeviceInfo));
        return ESP_OK;

    } else {
        return ESP_FAIL;
    }
}

static httpd_uri_t device = {
    .uri       = "/device",
    .method    = HTTP_GET,
    .handler   = get_device_handler,
//    .user_ctx  = &device_info or "response string"
};

/* An HTTP GET Cell info handler */
static esp_err_t get_cell_handler(httpd_req_t *req)
{
    if (checkAuthentication(req) == ESP_OK) {
        /* Read URL query string length and allocate memory for length + 1,
        * extra byte for null termination */
        char *querybuf;
        size_t buf_len;
        char cellId[2];
        char commandLine[30];
        //memset(response, 0, CELLBUFFERTRANSMITSIZE);

        buf_len = httpd_req_get_url_query_len(req) + 1;
        ESP_LOGI(HTTP_TAG, "Query length => %d", buf_len);

        if (buf_len > 1) {
            querybuf = malloc(buf_len);
            if (httpd_req_get_url_query_str(req, querybuf, buf_len) == ESP_OK)
            {
                ESP_LOGI(HTTP_TAG, "Found URL query => %s", querybuf);
                /* Get value of expected key from query string */
                if (httpd_query_key_value(querybuf, "id", cellId, sizeof(cellId)) == ESP_OK)
                {
                    ESP_LOGI(HTTP_TAG, "Found URL query parameter: cellId = %s", cellId);
                    char *command = "rcd";
                    snprintf(commandLine, CELLBUFFERTRANSMITSIZE, "%s %s\r\n", command, cellId);
                    ESP_LOGI(HTTP_TAG, "CommandLine = %s", commandLine);
                    ProcessCommandLine(commandLine);
                    ESP_LOGI(HTTP_TAG, "Command Result = %s", g_http_command_result);
                    httpd_resp_send(req, g_http_command_result, strlen(g_http_command_result));
                } else {
                    //ESP_LOGW(HTTP_TAG, "Command Result = %s", m_CommandResult);
                    httpd_resp_send(req, "No cell id provided", 21);
                    return ESP_FAIL;
                }
            } else {
                free(querybuf);
            }
            return ESP_OK;
        }
        return ESP_FAIL;
    } else {
        return ESP_FAIL;
    }
}

static httpd_uri_t cell = {
    .uri       = "/cell",
    .method    = HTTP_GET,
    .handler   = get_cell_handler,
//    .user_ctx  = "response string"
};

/* An HTTP POST file handler */
static esp_err_t post_file_handler(httpd_req_t *req)
{
    if (checkAuthentication(req) == ESP_OK) {
        /* Read URL data from body binary file */
        char buf[100];
        int ret, remaining = req->content_len;

        while (remaining > 0) {
            /* Read the data for the request */
            if ((ret = httpd_req_recv(req, buf, MIN(remaining, sizeof(buf)))) <= 0) {
                if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
                    /* Retry receiving if timeout occurred */
                    continue;
                }
                return ESP_FAIL;
            }

            /* Send back the same data */
            //httpd_resp_send_chunk(req, buf, ret);
            remaining -= ret;

            /* Log data received */
            ESP_LOGI(HTTP_TAG, "=========== RECEIVED DATA ==========");
            ESP_LOGI(HTTP_TAG, "%.*s", ret, buf);
            ESP_LOGI(HTTP_TAG, "====================================");
        }
        // End response
        //httpd_resp_send_chunk(req, NULL, 0);
        const char resp[] = "URI POST Received";
        httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
        return ESP_OK;
    } else {
        return ESP_FAIL;
    }
}

static httpd_uri_t file = {
    .uri       = "/file",
    .method    = HTTP_POST,
    .handler   = post_file_handler,
    //.user_ctx  = NULL
};

/* This handler enables the error handler http_404_error_handler() is registered.
 */
esp_err_t http_404_error_handler(httpd_req_t *req, httpd_err_code_t err)
{
    if (strcmp("/api", req->uri) == 0) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "/api URI is not available");
        /* Return ESP_OK to keep underlying socket open */
        return ESP_OK;
    } else if (strcmp("/", req->uri) == 0) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "/get URI is not available");
        /* Return ESP_OK to keep underlying socket open */
        return ESP_OK;
    } else if (strcmp("/cell", req->uri) == 0) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "/get URI is not available");
        /* Return ESP_OK to keep underlying socket open */
        return ESP_OK;
    } else if (strcmp("/device", req->uri) == 0) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "/get URI is not available");
        /* Return ESP_OK to keep underlying socket open */
        return ESP_OK;
    } else if (strcmp("/config", req->uri) == 0) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "/get URI is not available");
        /* Return ESP_OK to keep underlying socket open */
        return ESP_OK;
    }

    /* For any other URI send 404 and close socket */
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Some 404 error message");
    return ESP_FAIL;
}

/**
 * Jquery get handler is requested when accessing the web page.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_jquery_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "Jquery requested");

    httpd_resp_set_type(req, "application/javascript");
    httpd_resp_send(req, (const char *)jquery_3_3_1_min_js_start, jquery_3_3_1_min_js_end - jquery_3_3_1_min_js_start);

    return ESP_OK;
}

/**
 * Sends the index.html page.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_index_html_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "index.html requested");

    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, (const char *)index_html_start, index_html_end - index_html_start);

    return ESP_OK;
}


/**
 * Sends the CellPlot.html page.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_cellplot_html_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "CellPlot.html requested");

    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, (const char *)CellPlot_html_start, CellPlot_html_end - CellPlot_html_start);

    return ESP_OK;
}

/**
 * Sends the config.html page.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_config_html_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "config.html requested");

    if (checkAuthentication(req) == ESP_OK) {
        httpd_resp_set_type(req, "text/html");
        httpd_resp_send(req, (const char *)config_html_start, config_html_end - config_html_start);
        return ESP_OK;
    } else {
        return ESP_FAIL;
    }
}

static httpd_uri_t config_html = {
        .uri = "/config",
        .method = HTTP_GET,
        .handler = http_server_config_html_handler,
//                .user_ctx = NULL
};

/**
 * app.css get handler is requested when accessing the web page.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_app_css_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "app.css requested");

    httpd_resp_set_type(req, "text/css");
    httpd_resp_send(req, (const char *)app_css_start, app_css_end - app_css_start);

    return ESP_OK;
}

/**
 * app.js get handler is requested when accessing the web page.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_app_js_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "app.js requested");

    httpd_resp_set_type(req, "application/javascript");
    httpd_resp_send(req, (const char *)app_js_start, app_js_end - app_js_start);

    return ESP_OK;
}

/**
 * app.js get handler is requested when accessing the web page.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_config_js_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "config requested");

    httpd_resp_set_type(req, "application/javascript");
    httpd_resp_send(req, (const char *)config_js_start, config_js_end - config_js_start);

    return ESP_OK;
}

/**
 * Receives the .bin file fia the web page and handles the firmware update
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK, otherwise ESP_FAIL if timeout occurs and the update cannot be started.
 */
esp_err_t http_server_OTA_update_handler(httpd_req_t *req)
{
    esp_ota_handle_t ota_handle;

    char ota_buff[1024];
    int content_length = req->content_len;
    int content_received = 0;
    int recv_len;
    bool is_req_body_started = false;
    bool flash_successful = false;

    const esp_partition_t *update_partition = esp_ota_get_next_update_partition(NULL);

    ESP_LOGI(HTTP_TAG, "req->uri is %s", req->uri);
    ESP_LOGI(HTTP_TAG, "req->content_len is %d", req->content_len);
//    ESP_LOGW(HTTP_TAG, "req->handle is %s", req->handle);
//    ESP_LOGW(HTTP_TAG, "req->handle is %s", req->user_ctx);


    do
    {
        // Read the data for the request
        if ((recv_len = httpd_req_recv(req, ota_buff, MIN(content_length, sizeof(ota_buff)))) < 0)
        {
            // Check if timeout occurred
            if (recv_len == HTTPD_SOCK_ERR_TIMEOUT)
            {
                ESP_LOGE(HTTP_TAG, "http_server_OTA_update_handler: Socket Timeout");
                continue; ///> Retry receiving if timeout occurred
            }
            ESP_LOGE(HTTP_TAG, "http_server_OTA_update_handler: OTA other Error %d", recv_len);
            return ESP_FAIL;
        }
        printf("http_server_OTA_update_handler: OTA RX: %d of %d\r", content_received, content_length);

        // Is this the first data we are receiving
        // If so, it will have the information in the header that we need.
        if (!is_req_body_started)
        {
            is_req_body_started = true;

            // Get the location of the .bin file content (remove the web form data)
            ESP_LOGI(HTTP_TAG, "ota_buff:  %s", ota_buff);
            char *body_start_p = strstr(ota_buff, "\r\n\r\n") + 4;  // TODO: define this and take the strlen.
            int body_part_len = recv_len - (body_start_p - ota_buff);

            printf("http_server_OTA_update_handler: OTA file size: %d\r\n", content_length);
            ESP_LOGI(HTTP_TAG, "body_start_p:  %s", body_start_p);

            esp_err_t err = esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &ota_handle);
            if (err != ESP_OK)
            {
                printf("http_server_OTA_update_handler: Error with OTA begin, cancelling OTA\r\n");
                return ESP_FAIL;
            }
            else
            {
                //printf("http_server_OTA_update_handler: Writing to partition subtype %d at offset 0x%x\r\n", update_partition->subtype, update_partition->address);
            }

            // Write this first part of the data
            esp_ota_write(ota_handle, body_start_p, body_part_len);
            content_received += body_part_len;
        }
        else
        {
            // Write OTA data
            esp_ota_write(ota_handle, ota_buff, recv_len);
            content_received += recv_len;
        }

    } while (recv_len > 0 && content_received < content_length);

    if (esp_ota_end(ota_handle) == ESP_OK)
    {
        // Lets update the partition
        if (esp_ota_set_boot_partition(update_partition) == ESP_OK)
        {
            const esp_partition_t *boot_partition = esp_ota_get_boot_partition();
            //ESP_LOGI(HTTP_TAG, "http_server_OTA_update_handler: Next boot partition subtype %d at offset 0x%x", boot_partition->subtype, boot_partition->address);
            ESP_LOGI(HTTP_TAG, "http_server_OTA_update_handler: Next boot partition subtype %d at offset 0x%"PRIu32, boot_partition->subtype, boot_partition->address);
            flash_successful = true;
        }
        else
        {
            ESP_LOGW(HTTP_TAG, "http_server_OTA_update_handler: FLASHED ERROR!!!");
        }
    }
    else
    {
        ESP_LOGW(HTTP_TAG, "http_server_OTA_update_handler: esp_ota_end ERROR!!!");
    }

    // We won't update the global variables throughout the file, so send the message about the status
    if (flash_successful) {
        http_server_monitor_send_message(HTTP_MSG_OTA_UPDATE_SUCCESSFUL);
    } else {
        http_server_monitor_send_message(HTTP_MSG_OTA_UPDATE_FAILED);
    }

    return ESP_OK;
}

/**
 * OTA status handler responds with the firmware update status after the OTA update is started
 * and responds with the compile time/date when the page is first requested
 * @param req HTTP request for which the uri needs to be handled
 * @return ESP_OK
 */
esp_err_t http_server_OTA_status_handler(httpd_req_t *req)
{
    const esp_app_desc_t *ver;
    ver = esp_ota_get_app_description();
    cJSON *root;
    char *out;

    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "ota_update_status", cJSON_CreateNumber(s_fw_update_status));
    cJSON_AddItemToObject(root, "firware_ver", cJSON_CreateString(ver->version));
    cJSON_AddItemToObject(root, "compile_date", cJSON_CreateString(ver->date));
    cJSON_AddItemToObject(root, "compile_time", cJSON_CreateString(ver->time));
    cJSON_AddItemToObject(root, "radio_firmware_ver", cJSON_CreateString(CtrlMngrControlInfo()->radio_fw_version));

#ifdef DUMMY_CELL_DATA_TEST
    cJSON_AddItemToObject(root, "dummy_data", cJSON_CreateNumber(1));
#else
    cJSON_AddItemToObject(root, "dummy_data", cJSON_CreateNumber(0));
#endif

    out = cJSON_PrintUnformatted(root);

    ESP_LOGD(HTTP_TAG, "%s",out);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, out, strlen(out));

    cJSON_free(out);
    cJSON_Delete(root);

    return ESP_OK;
}


/**
 * wifiConnect.json handler is invoked after the connect button is pressed
 * and handles receiving the SSID and password entered by the user
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_wifi_connect_json_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "/wifiConnect.json requested");

    size_t len_ssid = 0, len_pass = 0, len_staticIp = 0, len_netMask=0, len_gateway=0;
    char *ssid_str = NULL, *pass_str = NULL;
    char *staticIp = NULL;
    char *staticNetMask = NULL;
    char *staticGateway = NULL;

    // Get SSID header
    len_ssid = httpd_req_get_hdr_value_len(req, "my-connect-ssid") + 1;
    if (len_ssid > 1)
    {
        ssid_str = malloc(len_ssid);
        if (httpd_req_get_hdr_value_str(req, "my-connect-ssid", ssid_str, len_ssid) == ESP_OK)
        {
            ESP_LOGI(HTTP_TAG, "http_server_wifi_connect_json_handler: Found header => my-connect-ssid: %s", ssid_str);
        }
    }

    // Get Password header
    len_pass = httpd_req_get_hdr_value_len(req, "my-connect-pwd") + 1;
    if (len_pass > 1)
    {
        pass_str = malloc(len_pass);
        if (httpd_req_get_hdr_value_str(req, "my-connect-pwd", pass_str, len_pass) == ESP_OK)
        {
            ESP_LOGI(HTTP_TAG, "http_server_wifi_connect_json_handler: Found header => my-connect-pwd: %s", pass_str);
        }
    }

    // Static IP address enabled.
    len_staticIp = httpd_req_get_hdr_value_len(req, "my-connect-static_ip") + 1;

    if (len_staticIp > 1){
        SetStaticIpFlag(true);
        // Get static ip header
//        len_staticIp = httpd_req_get_hdr_value_len(req, "my-connect-static_ip") + 1;
        if (len_staticIp > 1)
        {
            staticIp = malloc(len_staticIp);
            if (httpd_req_get_hdr_value_str(req, "my-connect-static_ip", staticIp, len_staticIp) == ESP_OK)
            {
                ESP_LOGI(HTTP_TAG, "http_server_wifi_connect_json_handler: Found header => my-connect-static_ip: %s", staticIp);
            }
        }


        // Get static netmask header
        len_netMask = httpd_req_get_hdr_value_len(req, "my-connect-netmask") + 1;
        if (len_netMask > 1)
        {
            staticNetMask = malloc(len_netMask);
            if (httpd_req_get_hdr_value_str(req, "my-connect-netmask", staticNetMask, len_netMask) == ESP_OK)
            {
                ESP_LOGI(HTTP_TAG, "http_server_wifi_connect_json_handler: Found header => my-connect-netmask: %s", staticNetMask);
            }
        }

        // Get static gateway header
        len_gateway = httpd_req_get_hdr_value_len(req, "my-connect-gateway") + 1;
        if (len_gateway > 1)
        {
            staticGateway = malloc(len_gateway);
            if (httpd_req_get_hdr_value_str(req, "my-connect-gateway", staticGateway, len_gateway) == ESP_OK)
            {
                ESP_LOGI(HTTP_TAG, "http_server_wifi_connect_json_handler: Found header => my-connect-gateway: %s", staticGateway);
            }
        }

        SetReceivedStaticIp(staticIp, staticNetMask, staticGateway);

        free(staticIp);
        free(staticNetMask);
        free(staticGateway);
    } else {
        ESP_LOGW(HTTP_TAG,"No data found in the static ip field. DHCP is configured.");
        SetStaticIpFlag(false);
    }

    // Update the Wifi networks configuration and let the wifi application know
    wifi_config_t* wifi_config = wifi_app_get_wifi_config();
    memset(wifi_config, 0x00, sizeof(wifi_config_t));
    memcpy(wifi_config->sta.ssid, ssid_str, len_ssid);
    memcpy(wifi_config->sta.password, pass_str, len_pass);
    wifi_app_send_message(WIFI_APP_MSG_CONNECTING_FROM_HTTP_SERVER);

    free(ssid_str);
    free(pass_str);

    return ESP_OK;
}


/**
 * wifiConnectStatus handler updates the connection status for the web page.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_wifi_connect_status_json_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "/wifiConnectStatus requested");

    char statusJSON[100];

    sprintf(statusJSON, "{\"wifi_connect_status\":%d}", s_wifi_connect_status);
    ESP_LOGI(HTTP_TAG,"%s",statusJSON);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, statusJSON, strlen(statusJSON));

    return ESP_OK;
}

/**
 * wifiConnectInfo.json handler updates the web page with connection information.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_get_wifi_connect_info_json_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "/wifiConnectInfo.json requested");

    cJSON *root;
    char *out;
    char ipInfoJSON[200];
    memset(ipInfoJSON, 0, sizeof(ipInfoJSON));
    char ip[IP4ADDR_STRLEN_MAX];
    char netmask[IP4ADDR_STRLEN_MAX];
    char gw[IP4ADDR_STRLEN_MAX];

    ESP_LOGI(HTTP_TAG, "g_wifi_connect_status: %d ",s_wifi_connect_status);

    if (s_wifi_connect_status == HTTP_WIFI_STATUS_CONNECT_SUCCESS)
    {
        wifi_ap_record_t wifi_data;
        ESP_ERROR_CHECK(esp_wifi_sta_get_ap_info(&wifi_data));
        char *ssid = (char*)wifi_data.ssid;

        esp_netif_ip_info_t ip_info;
        ESP_ERROR_CHECK(esp_netif_get_ip_info(gEspNetIfSta, &ip_info));
        esp_ip4addr_ntoa(&ip_info.ip, ip, IP4ADDR_STRLEN_MAX);
        esp_ip4addr_ntoa(&ip_info.netmask, netmask, IP4ADDR_STRLEN_MAX);
        esp_ip4addr_ntoa(&ip_info.gw, gw, IP4ADDR_STRLEN_MAX);

        root = cJSON_CreateObject();
        cJSON_AddItemToObject(root, "ip", cJSON_CreateString(ip));
        cJSON_AddItemToObject(root, "netmask", cJSON_CreateString(netmask));
        cJSON_AddItemToObject(root, "gw", cJSON_CreateString(gw));
        cJSON_AddItemToObject(root, "ap", cJSON_CreateString(ssid));
        cJSON_AddItemToObject(root, "rssi", cJSON_CreateNumber(wifi_data.rssi));

        out = cJSON_PrintUnformatted(root);
        strcpy(ipInfoJSON, out);
        cJSON_free(out);
        cJSON_Delete(root);

//        sprintf(ipInfoJSON, "{\"ip\":\"%s\",\"netmask\":\"%s\",\"gw\":\"%s\",\"ap\":\"%s\",\"rssi\":\"%d\"}",
//                                ip, netmask, gw, ssid, wifi_data.rssi );
        ESP_LOGI(HTTP_TAG, "%s",ipInfoJSON);
        ESP_LOGI(HTTP_TAG, "Send Message to wifi app to check for the wifi mode.");
        wifi_app_send_message(WIFI_APP_MSG_CHECK_WIFI_MODE);

    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, ipInfoJSON, strlen(ipInfoJSON));

    return ESP_OK;
}

/**
 * wifiDisconnect.json handler responds by sending a message to the Wifi application to disconnect.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_wifi_disconnect_json_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "wifiDisconect.json requested");

    wifi_app_send_message(WIFI_APP_MSG_USER_REQUESTED_STA_DISCONNECT);

    return ESP_OK;
}

/**
 * hardWareSettingsInfo.json handler updates the web page with hardware settings information.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_get_hardware_settings_info_json_handler(httpd_req_t *req)
{
    cJSON *root;
    char *out;
    ESP_LOGI(HTTP_TAG, "/hardwareSettingsInfo.json requested");

    char hwInfoJSON[200];
    memset(hwInfoJSON, 0, sizeof(hwInfoJSON));

    ESP_LOGI(HTTP_TAG, "s_wifi_connect_status: %d ",s_wifi_connect_status);


    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "tc", cJSON_CreateNumber(CtrlMngrGetNumberCellsPaired()));
    cJSON_AddItemToObject(root, "ci", cJSON_CreateString(CtrlMngrGetDeviceSrn()));
    cJSON_AddItemToObject(root, "est", cJSON_CreateString(get_serial_type()));
    cJSON_AddItemToObject(root, "pst", cJSON_CreateString(get_power_supply_type()));
    cJSON_AddItemToObject(root, "cst", cJSON_CreateNumber(CtrlMngrControlInfo()->currentSensorType));
    cJSON_AddItemToObject(root, "csm", cJSON_CreateNumber(CtrlMngrControlInfo()->csMultiplier));
    cJSON_AddItemToObject(root, "dps", cJSON_CreateString(IS_DOWN_PORT_DETECTED()?ENABLE:DISABLE));
    cJSON_AddItemToObject(root, "ats", cJSON_CreateString(IS_AUTO_TERN_ENABLE()?DISABLE:ENABLE));

    out = cJSON_PrintUnformatted(root);
    strcpy(hwInfoJSON, out);
//        ESP_LOGI(HTTP_TAG, "%s",out);
    cJSON_free(out);
    cJSON_Delete(root);


//    memcpy(ipInfoJSON,out,sizeof(ipInfoJSON));

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, hwInfoJSON, strlen(hwInfoJSON));

    return ESP_OK;
}

/**
 * getCellConfigurationData.json handler updates the web page with cell configuration data.
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_get_cell_configuration_data_json_handler(httpd_req_t *req)
{
    cJSON *root;
    char *out;
    ESP_LOGI(HTTP_TAG, "/getCellConfigurationData");

    char info_data[300];
    memset(info_data, 0, sizeof(info_data));

    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "max_cell_voltage", cJSON_CreateNumber(CtrlMngrGetConfigParam()->max_critical_cell_voltage_threshold));
    cJSON_AddItemToObject(root, "min_cell_voltage", cJSON_CreateNumber(CtrlMngrGetConfigParam()->min_critical_cell_voltage_threshold));
    cJSON_AddItemToObject(root, "sleep_voltage_threshold", cJSON_CreateNumber(CtrlMngrGetConfigParam()->sleep_voltage_threshold));
    cJSON_AddItemToObject(root, "cell_balance_threshold", cJSON_CreateNumber(CtrlMngrGetConfigParam()->max_shunting_cell_voltage));
    cJSON_AddItemToObject(root, "high_cell_resistance", cJSON_CreateNumber(CtrlMngrGetConfigParam()->max_cell_resistance));
    cJSON_AddItemToObject(root, "max_cell_temperature", cJSON_CreateNumber(round(convert_to_temperature(CtrlMngrGetConfigParam()->max_ntc_resistance))));
    cJSON_AddItemToObject(root, "min_cell_temperature", cJSON_CreateNumber(round(convert_to_temperature(CtrlMngrGetConfigParam()->min_ntc_resistance))));
    cJSON_AddItemToObject(root, "shunt_temperature_threshold", cJSON_CreateNumber(round(convert_to_temperature(CtrlMngrGetConfigParam()->min_shunt_ntc))));
    cJSON_AddItemToObject(root, "temperature_hysteresis", cJSON_CreateNumber(round(convert_to_temperature(CtrlMngrGetConfigParam()->ntc_resistance_hyst))));
    cJSON_AddItemToObject(root, "voltage_hysteresis", cJSON_CreateNumber(CtrlMngrGetConfigParam()->cell_volt_hyst));

    out = cJSON_PrintUnformatted(root);
    strcpy(info_data, out);
//    ESP_LOGI(HTTP_TAG, "%s",out);
    cJSON_free(out);
    cJSON_Delete(root);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, info_data, strlen(info_data));

    return ESP_OK;
}

static esp_err_t http_server_update_cells_configuration_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG,"/updateCellConfiguration");

    size_t received_len;
    char *received_str = NULL;
    uint16_t received_value, ntc_resistance_value;

    received_len = httpd_req_get_hdr_value_len(req, "max_cell_voltage") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"max_cell_voltage", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ESP_LOGI(HTTP_TAG,"max cell voltage: %d",received_value);

            if (CtrlMngrGetConfigParam()->max_critical_cell_voltage_threshold != received_value){
                CtrlMngrGetConfigParam()->max_critical_cell_voltage_threshold = received_value;
                    FlashWrite(m_NVM_KeyString[NVM_CRITICAL_CELL_THRESHOLD_MAX], CtrlMngrGetConfigParam()->max_critical_cell_voltage_threshold);
            } else {
                ESP_LOGW(HTTP_TAG,"max_cell_voltage not updated");
            }
        }
    }

    received_len = httpd_req_get_hdr_value_len(req, "min_cell_voltage") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"min_cell_voltage", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ESP_LOGI(HTTP_TAG,"min_cell_voltage: %d",received_value);

            if (CtrlMngrGetConfigParam()->min_critical_cell_voltage_threshold != received_value){
                CtrlMngrGetConfigParam()->min_critical_cell_voltage_threshold = received_value;
                    FlashWrite(m_NVM_KeyString[NVM_CRITICAL_CELL_THRESHOLD_MIN], CtrlMngrGetConfigParam()->min_critical_cell_voltage_threshold);
            } else {
                ESP_LOGW(HTTP_TAG,"min_cell_voltage not updated");
            }
        }
    }

    received_len = httpd_req_get_hdr_value_len(req, "sleep_voltage_threshold") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"sleep_voltage_threshold", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ESP_LOGI(HTTP_TAG,"sleep_voltage_threshold: %d",received_value);

            if (CtrlMngrGetConfigParam()->sleep_voltage_threshold != received_value){
                CtrlMngrGetConfigParam()->sleep_voltage_threshold = received_value;
                    FlashWrite(m_NVM_KeyString[NVM_CELL_SLEEP_VOLTAGE_THRESH], CtrlMngrGetConfigParam()->sleep_voltage_threshold);
            } else {
                ESP_LOGW(HTTP_TAG,"sleep_voltage_threshold not updated");
            }
        }
    }

    received_len = httpd_req_get_hdr_value_len(req, "cell_balance_threshold") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"cell_balance_threshold", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ESP_LOGI(HTTP_TAG,"cell_balance_threshold: %d",received_value);

            if (CtrlMngrGetConfigParam()->max_shunting_cell_voltage != received_value){
                CtrlMngrGetConfigParam()->max_shunting_cell_voltage = received_value;
                    FlashWrite(m_NVM_KeyString[NVM_SHUNTING_CELL_VOLT_MAX], CtrlMngrGetConfigParam()->max_shunting_cell_voltage);
            } else {
                ESP_LOGW(HTTP_TAG,"cell_balance_threshold not updated");
            }
        }
    }


    received_len = httpd_req_get_hdr_value_len(req, "high_cell_resistance") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"high_cell_resistance", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ESP_LOGI(HTTP_TAG,"high_cell_resistance: %d",received_value);

            if (CtrlMngrGetConfigParam()->max_cell_resistance != received_value){
                CtrlMngrGetConfigParam()->max_cell_resistance = received_value;
                    FlashWrite(m_NVM_KeyString[NVM_CELL_HIGH_RESISTANCE], CtrlMngrGetConfigParam()->max_cell_resistance);
            } else {
                ESP_LOGW(HTTP_TAG,"high_cell_resistance not updated");
            }
        }
    }

    received_len = httpd_req_get_hdr_value_len(req, "max_cell_temperature") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"max_cell_temperature", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ntc_resistance_value = round(convert_to_ntc_resistance(received_value));
            ESP_LOGI(HTTP_TAG,"max_cell_temperature in celcius: %d",received_value);
            ESP_LOGI(HTTP_TAG,"max_cell_temperature in ntc resistance: %d",ntc_resistance_value);

            if (CtrlMngrGetConfigParam()->max_ntc_resistance != ntc_resistance_value){
                CtrlMngrGetConfigParam()->max_ntc_resistance = ntc_resistance_value;
                FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_MAX], CtrlMngrGetConfigParam()->max_ntc_resistance);
            } else {
                ESP_LOGW(HTTP_TAG,"max_cell_temperature not updated");
            }
        }
    }

    received_len = httpd_req_get_hdr_value_len(req, "min_cell_temperature") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"min_cell_temperature", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ntc_resistance_value = round(convert_to_ntc_resistance(received_value));
            ESP_LOGI(HTTP_TAG,"min_cell_temperature in celcius:: %d",received_value);
            ESP_LOGI(HTTP_TAG,"min_cell_temperature in ntc resistance: %d",ntc_resistance_value);

            if (CtrlMngrGetConfigParam()->min_ntc_resistance != ntc_resistance_value){
                CtrlMngrGetConfigParam()->min_ntc_resistance = ntc_resistance_value;
                    FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_MIN], CtrlMngrGetConfigParam()->min_ntc_resistance);
            } else {
                ESP_LOGW(HTTP_TAG,"min_cell_temperature not updated");
            }
        }
    }

    received_len = httpd_req_get_hdr_value_len(req, "shunt_temperature_threshold") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"shunt_temperature_threshold", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ntc_resistance_value = round(convert_to_ntc_resistance(received_value));
            ESP_LOGI(HTTP_TAG,"shunt_temperature_threshold in celcius: %d",received_value);
            ESP_LOGI(HTTP_TAG,"shunt_temperature_threshold in ntc resistance: %d",ntc_resistance_value);

            if (CtrlMngrGetConfigParam()->min_shunt_ntc != ntc_resistance_value){
                CtrlMngrGetConfigParam()->min_shunt_ntc = ntc_resistance_value;
                    FlashWrite(m_NVM_KeyString[NVM_SHUNT_NTC_MAX], CtrlMngrGetConfigParam()->min_shunt_ntc);
            } else {
                ESP_LOGW(HTTP_TAG,"shunt_temperature_threshold not updated");
            }
        }
    }

    received_len = httpd_req_get_hdr_value_len(req, "temperature_hysteresis") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"temperature_hysteresis", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ESP_LOGI(HTTP_TAG,"temperature_hysteresis: %d",received_value);

            if (CtrlMngrGetConfigParam()->ntc_resistance_hyst != received_value){
                CtrlMngrGetConfigParam()->ntc_resistance_hyst = received_value;
                    FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_HYST], CtrlMngrGetConfigParam()->ntc_resistance_hyst);
            } else {
                ESP_LOGW(HTTP_TAG,"temperature_hysteresis not updated");
            }
        }
    }

    received_len = httpd_req_get_hdr_value_len(req, "voltage_hysteresis") + 1;
    if (received_len > 1)
    {
        received_str = malloc(received_len);
        if (httpd_req_get_hdr_value_str(req,"voltage_hysteresis", received_str, received_len) == ESP_OK)
        {
            received_value = atoi(received_str);
            ESP_LOGI(HTTP_TAG,"voltage_hysteresis: %d",received_value);

            if (CtrlMngrGetConfigParam()->cell_volt_hyst != received_value){
                CtrlMngrGetConfigParam()->cell_volt_hyst = received_value;
                    FlashWrite(m_NVM_KeyString[NVM_CELL_VOLT_HYST], CtrlMngrGetConfigParam()->cell_volt_hyst);
            } else {
                ESP_LOGW(HTTP_TAG,"voltage_hysteresis not updated");
            }
        }
    }

    g_ConfigurationFlag |= CONFIG_COMPLETE;
    g_ConfigurationFlag |= CONFIG_CELL_UPDATES;
    char statusJSON[50];
    sprintf(statusJSON, "{\"result\":%d}", 1);
    ESP_LOGI(HTTP_TAG,"%s",statusJSON);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, statusJSON, strlen(statusJSON));
    return ESP_OK;
}

static esp_err_t http_server_update_cells_configuration_status_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG,"/cellConfigurationStatus");
    char statusJSON[100];
    sprintf(statusJSON, "{\"cell_configuration_status\":%d}", g_ConfigurationFlag);
    ESP_LOGI(HTTP_TAG,"%s",statusJSON);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, statusJSON, strlen(statusJSON));
    return ESP_OK;
}

/**
 * restartController.json handler request for a controller reboot
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_restart_controller_json_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "/restartController requested");

    size_t len_serialType = 0, len_powerType = 0, len_current_sensorType =0, len_csm = 0;
    char *serialType_str = NULL, *powerType_str = NULL, *currentSensorType_str = NULL, *csm_str = NULL;
    uint8_t csm_val;
    int cst_val;

    // Get serial type header
    len_serialType = httpd_req_get_hdr_value_len(req, "serial-type-option") + 1;

    if (len_serialType > 1)
    {
        serialType_str = malloc(len_serialType);
        if (httpd_req_get_hdr_value_str(req, "serial-type-option", serialType_str, len_serialType) == ESP_OK)
        {
            ESP_LOGI(HTTP_TAG, "http_server_restart_controller_json_handler: Found header => serial-type-option: %s", serialType_str);
            if(strcmp(serialType_str, "RS-232") == 0){
                FlashWrite(m_NVM_KeyString[NVM_EXTERNAL_DEVICE_SERIAL_TYPE], (CtrlMngrControlInfo()->serialType = SERIAL_RS232));
            } else if (strcmp(serialType_str, "RS-485") == 0) {
                FlashWrite(m_NVM_KeyString[NVM_EXTERNAL_DEVICE_SERIAL_TYPE], (CtrlMngrControlInfo()->serialType = SERIAL_RS485));
            } else {
                ESP_LOGW(HTTP_TAG,"Serial type not updated");
            }
        }
    }

    len_powerType = httpd_req_get_hdr_value_len(req, "power-type-option") + 1;
    if (len_powerType > 1)
    {
        powerType_str = malloc(len_powerType);
        if (httpd_req_get_hdr_value_str(req, "power-type-option", powerType_str, len_powerType) == ESP_OK)
        {
            ESP_LOGI(HTTP_TAG, "http_server_restart_controller_json_handler: Found header => power-type-option: %s", powerType_str);
            if(strcmp(powerType_str, PS_EXTERNAL) == 0){
                FlashWrite(m_NVM_KeyString[NVM_POWERSUPPLY], (CtrlMngrControlInfo()->powerSupply = POWER_SUPPLY_EXTERNAL));
            } else if (strcmp(powerType_str, PS_BPU) == 0) {
                FlashWrite(m_NVM_KeyString[NVM_POWERSUPPLY], (CtrlMngrControlInfo()->powerSupply = POWER_SUPPLY_BPU));
            } else if (strcmp(powerType_str, PS_BATTERY) == 0) {
                FlashWrite(m_NVM_KeyString[NVM_POWERSUPPLY], (CtrlMngrControlInfo()->powerSupply = POWER_SUPPLY_BATTERY));
            } else {
                ESP_LOGW(HTTP_TAG,"Power supply type not updated");
            }
        }
    }

    len_current_sensorType = httpd_req_get_hdr_value_len(req, "current-sensor-type-option") + 1;
    if (len_current_sensorType > 1)
    {
        currentSensorType_str = malloc(len_current_sensorType);
        if (httpd_req_get_hdr_value_str(req, "current-sensor-type-option", currentSensorType_str, len_current_sensorType) == ESP_OK)
        {
            ESP_LOGI(HTTP_TAG, "http_server_restart_controller_json_handler: Found header =>current-sensor-type-option: %s", currentSensorType_str);
            cst_val = atoi(currentSensorType_str);
            if (cst_val != 0){
                FlashWrite(m_NVM_KeyString[NVM_ADC_CURRENTSENSORTYPE], (CtrlMngrControlInfo()->currentSensorType = cst_val));
            }else{
                ESP_LOGW(HTTP_TAG,"Current sensor type not updated");
            }
        }
    }

    len_csm = httpd_req_get_hdr_value_len(req, "current-sensor-multiplier-option") + 1;
    if (len_csm > 1)
    {
        csm_str = malloc(len_csm);
        if (httpd_req_get_hdr_value_str(req,"current-sensor-multiplier-option", csm_str, len_csm) == ESP_OK)
        {
            ESP_LOGI(HTTP_TAG, "http_server_restart_controller_json_handler: Found header =>current-sensor-multiplier-option: %s", csm_str);
            csm_val = atoi(csm_str);
            ESP_LOGI(HTTP_TAG,"Current multiplier: %d",csm_val);
            if (csm_val >= MIN_CURRENT_SENSOR_MULTIPLIER && csm_val <= MAX_CURRENT_SENSOR_MULTIPLIER){
                if (CtrlMngrControlInfo()->csMultiplier != csm_val){
                    CtrlMngrControlInfo()->csMultiplier = csm_val;
                    FlashWrite(m_NVM_KeyString[NVM_CS_MULTIPLIER], CtrlMngrControlInfo()->csMultiplier);
                }
            } else {
                ESP_LOGW(HTTP_TAG,"Current sensor multiplier not updated");
            }
        }
    }

    free(serialType_str);
    free(powerType_str);
    free(currentSensorType_str);
    free(csm_str);

    s_restart_update_status = UPDATE_SUCCESSFUL;
    vTaskDelay(1000/portTICK_PERIOD_MS);
    http_server_update_reset_timer();

    return ESP_OK;

}

/**
 * status handler responds with the restart update status after the settings update is done
 */
esp_err_t http_server_restart_status_handler(httpd_req_t *req)
{

    char restartJSON[1000];

    ESP_LOGI(HTTP_TAG, "restart status updated requested");

    sprintf(restartJSON, "{\"restart_update_status\":%d}", s_restart_update_status);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, restartJSON, strlen(restartJSON));

    return ESP_OK;
}

/*
 * Current readings.
 */
static esp_err_t http_server_get_current_readings_handler(httpd_req_t *req)
{
    ESP_LOGD(HTTP_TAG,"/currentReading");
    cJSON *root;
    char *out;



    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "current_reading", cJSON_CreateNumber(adc_get_current()));
    cJSON_AddItemToObject(root, "baseline_low", cJSON_CreateNumber(CtrlMngrControlInfo()->current_baseline_low));
    cJSON_AddItemToObject(root, "baseline_high", cJSON_CreateNumber(CtrlMngrControlInfo()->current_baseline_high));
    out = cJSON_PrintUnformatted(root);

    ESP_LOGD(HTTP_TAG, "%s",out);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, out, strlen(out));

    cJSON_free(out);
    cJSON_Delete(root);

    return ESP_OK;
}

/*
 * Current sensor calibration
 */
static esp_err_t http_server_calibrate_current_sensor_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG,"/calibrateCurrentSensor");
    cJSON *root;
    char *out;
    uint16_t adc_baseline_low =0, adc_voltage_low =0;
    uint16_t adc_baseline_high =0, adc_voltage_high =0;
    bool status = true;

    // Calibration for LOW CHANNEL
    if ( !adc_calibrate_baseline(&adc_baseline_low, &adc_voltage_low, ADC2_CHANNEL_LOW) ) {
        ESP_LOGE(HTTP_TAG, "%s",INVALID_CURRENT_SENSOR);
        status = false;
    }

    // Calibration for HIGH CHANNEL
    if ( !adc_calibrate_baseline(&adc_baseline_high, &adc_voltage_high, ADC2_CHANNEL_HIGH) ) {
        ESP_LOGE(HTTP_TAG, "%s",INVALID_CURRENT_SENSOR);
        status = false;
    }

    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "current_sensor_calibration_status", cJSON_CreateNumber(status));
    out = cJSON_PrintUnformatted(root);

//    ESP_LOGW(HTTP_TAG, "%s",out);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, out, strlen(out));


    cJSON_free(out);
    cJSON_Delete(root);

    return ESP_OK;
}

/*
 * Update the cell data and displays it in the html
 */
static esp_err_t http_server_update_cell_data_handler(httpd_req_t *req)
{
    ESP_LOGD(HTTP_TAG,"/updateCellData");
    cJSON *root, *cell;
    char *out;
    cell_data_t *cell_data;

    root = cJSON_CreateArray();
    for (int x =1; x <= CtrlMngrGetNumberCellsPaired(); x++){
        cell_data = CtrlMngrGetCellData2(x);
        cJSON_AddItemToArray(root, cell = cJSON_CreateObject());
        cJSON_AddItemToObject(cell, "cell_id", cJSON_CreateNumber(cell_data->cellid));
        cJSON_AddItemToObject(cell, "cell", cJSON_CreateNumber(cell_data->volt));
        cJSON_AddItemToObject(cell, "cell_offset", cJSON_CreateNumber(cell_data->voltage_offset));
        cJSON_AddItemToObject(cell, "resistance", cJSON_CreateNumber(cell_data->resistance));
        cJSON_AddItemToObject(cell, "resistance_offset", cJSON_CreateNumber(cell_data->resistance_offSet));
        cJSON_AddItemToObject(cell, "temperature", cJSON_CreateNumber(round(convert_to_temperature(cell_data->ntc_res_external))));
        cJSON_AddItemToObject(cell, "temperature_offset", cJSON_CreateNumber(round(convert_to_temperature(cell_data->temperature_offSet))));
        cJSON_AddItemToObject(cell, "shunt_status", cJSON_CreateString(cell_data->cell_shunt_status ? ACTIVE : INACTIVE));
        cJSON_AddItemToObject(cell, "cell_loop", cJSON_CreateString(cell_data->cell_alarm_status ? ACTIVE : INACTIVE));
        cJSON_AddItemToObject(cell, "fw_ver", cJSON_CreateString(cell_data->fwVer));
        cJSON_AddItemToObject(cell, "post_resistance", cJSON_CreateNumber(cell_data->post_resistance));
        cJSON_AddItemToObject(cell, "initial_resistance", cJSON_CreateNumber(cell_data->initial_resistance));

    }

    out = cJSON_PrintUnformatted(root);
//    ESP_LOGW(HTTP_TAG,"%s",out);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, out, strlen(out));


    cJSON_free(out);
//    cJSON_Delete(cell);
    cJSON_Delete(root);
    return ESP_OK;
}

static esp_err_t http_server_get_system_fault_handler(httpd_req_t *req)
{
    ESP_LOGD(HTTP_TAG,"/getSystemFault");
    cJSON *root, *systemFault;
    char *out, *xbuffer;
    control_system_alarm_t *info;
    info = control_system_alarm();

    asprintf(&xbuffer,"Set to fail if detected a checksum error greater than %d%% of %d samples. Detected errors: %d Sample counter: %d.",
                (int)get_checksum_percentage(),
                (int)get_checksum_counter_limit(),
                (int)info->checksum_monitor.counter_error,
                info->checksum_monitor.counter);
    get_controller_system_fault(SYSTEMFAULT_CHECKSUMERROR)->description = xbuffer;


    root = cJSON_CreateArray();
    for (int x=SYSTEMFAULT_CHECKSUMERROR; x < SYSTEM_FAULT_MAX_INDEX; x++){
        cJSON_AddItemToArray(root, systemFault = cJSON_CreateObject());
        cJSON_AddItemToObject(systemFault, "system_fault_id", cJSON_CreateNumber(get_controller_system_fault(x)->id));
        cJSON_AddItemToObject(systemFault, "system_fault_title", cJSON_CreateString(get_controller_system_fault(x)->title));
        cJSON_AddItemToObject(systemFault, "system_fault_status", cJSON_CreateString((get_controller_system_fault(x)->status == OK) ? PASS_STRING : FAIL_STRING));
        cJSON_AddItemToObject(systemFault, "system_fault_description", cJSON_CreateString(get_controller_system_fault(x)->description));
    }

    out = cJSON_PrintUnformatted(root);
//    ESP_LOGI(HTTP_TAG,"%s",out);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, out, strlen(out));

    cJSON_free(out);
    cJSON_Delete(root); // this will delete memory alloted for systemFault.
    free(xbuffer);

    return ESP_OK;
}

/**
 * basicAuthentication.json handler is invoked after the update button is pressed
 * and handles receiving the username and password entered by the user
 * @param req HTTP request for which the uri needs to be handled.
 * @return ESP_OK
 */
static esp_err_t http_server_update_basic_authentication_info_handler(httpd_req_t *req)
{
    ESP_LOGI(HTTP_TAG, "/basicAuthentication");

    esp_err_t ret = ESP_OK;
    size_t user_name_len = 0, old_password_len = 0, new_password_len = 0;
    char *user_name_str = NULL, *old_password_str = NULL, *new_password_str = NULL;

    s_user_password_status = USER_PASSWORD_SUCCESSFUL;

    // Get username
    user_name_len = httpd_req_get_hdr_value_len(req, "user_name") + 1;
    if (user_name_len > 1) {
        user_name_str = malloc(user_name_len);

        if (httpd_req_get_hdr_value_str(req, "user_name", user_name_str, user_name_len) == ESP_OK) {
            ESP_LOGI(HTTP_TAG, "http_server_update_basic_authentication_info_handler: Found header => user_name: %s", user_name_str);
        }
    }

    // Get old password
    old_password_len = httpd_req_get_hdr_value_len(req, "old_user_password") + 1;
    if (old_password_len > 1) {
        old_password_str = malloc(old_password_len);

        if (httpd_req_get_hdr_value_str(req, "old_user_password", old_password_str, old_password_len) == ESP_OK) {
            ESP_LOGI(HTTP_TAG, "http_server_update_basic_authentication_info_handler: Found header => old_user_password: %s", old_password_str);
        }
    }

    // Get new password
    new_password_len = httpd_req_get_hdr_value_len(req, "new_user_password") + 1;
    if (new_password_len > 1) {
        new_password_str = malloc(new_password_len);

        if (httpd_req_get_hdr_value_str(req, "new_user_password", new_password_str, new_password_len) == ESP_OK) {
            ESP_LOGI(HTTP_TAG, "http_server_update_basic_authentication_info_handler: Found header => new_user_password: %s", new_password_str);
        }
    }

    if ( strcmp(old_password_str, s_user_password) != 0) {
        s_user_password_status = USER_PASSWORD_INVALID;
        ESP_LOGE(HTTP_TAG,"You entered an invalid old password.");
    } else {

        if (app_nvs_save_basic_auth_info(user_name_str, new_password_str) != ESP_OK){
            ESP_LOGE(HTTP_TAG,"Failed to save basic authentication to nvs.");
            s_user_password_status = USER_PASSWORD_SAVE_FAILED;
        }
    }

    free(user_name_str);
    free(old_password_str);
    free(new_password_str);

    vTaskDelay(1000/portTICK_PERIOD_MS);
    http_server_update_reset_timer();
    return ret;
}

/**
 * status handler responds with the restart update status after the settings update is done
 */
esp_err_t http_server_user_password_status_handler(httpd_req_t *req)
{

    char restartJSON[1000];

    ESP_LOGI(HTTP_TAG, "user password status updated requested");

    sprintf(restartJSON, "{\"user_password_status\":%d}", s_user_password_status);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, restartJSON, strlen(restartJSON));

    return ESP_OK;
}




static void httpd_register_basic_auth(httpd_handle_t server)
{
    char *user_name="";
    char *user_password="";

    user_name = calloc(1, sizeof(char));
    user_password = calloc(1, sizeof(char));
    basic_auth_info_t *basic_auth_info = calloc(1, sizeof(basic_auth_info_t));

    if (app_nvs_load_basic_auth_info(user_name, user_password)){
       ESP_LOGI(HTTP_TAG,"Loading basic authentication info from the nvs memory. user_name: %s, user_password: %s",user_name, user_password);
       if (basic_auth_info) {
          basic_auth_info->username = user_name;
          basic_auth_info->password = user_password;
       }
    } else {
       ESP_LOGI(HTTP_TAG,"Default setting of basic authentication info.");
       if (basic_auth_info) {
           basic_auth_info->username = CONFIG_ESP_BASIC_AUTH_USERNAME;
           basic_auth_info->password = CONFIG_ESP_BASIC_AUTH_PASSWORD;
       }
    }


    memset(s_user_name, 0, sizeof(s_user_name));
    memset(s_user_password, 0, sizeof(s_user_password));
    memcpy(s_user_name, basic_auth_info->username, strlen(basic_auth_info->username));
    memcpy(s_user_password, basic_auth_info->password, strlen(basic_auth_info->password));
    ESP_LOGI(HTTP_TAG,"s_user_name: %s, s_user_password: %s",s_user_name, s_user_password);

    device.user_ctx = basic_auth_info;
    httpd_register_uri_handler(server, &device);
    api.user_ctx = basic_auth_info;
    httpd_register_uri_handler(server, &api);
    cell.user_ctx = basic_auth_info;
    httpd_register_uri_handler(server, &cell);
    file.user_ctx = basic_auth_info;
    httpd_register_uri_handler(server, &file);
    config_html.user_ctx = basic_auth_info;
    httpd_register_uri_handler(server, &config_html);
}

static httpd_handle_t start_webserver(void)
{
    httpd_handle_t http_server_handle = NULL;

    // Generate the default configuration
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;

    // Start the httpd server
    ESP_LOGI(HTTP_TAG, "Starting server on port: '%d'", config.server_port);
    ESP_LOGI(HTTP_TAG, "MAC address: %s",CtrlMngrGetDeviceSrn() );

    // Create HTTP server monitor task
    xTaskCreatePinnedToCore(&http_server_monitor, "http_server_monitor", HTTP_SERVER_MONITOR_STACK_SIZE, NULL, HTTP_SERVER_MONITOR_PRIORITY, &s_task_http_server_monitor, HTTP_SERVER_MONITOR_CORE_ID);

    // Create the message queue
    s_http_server_monitor_queue_handle = xQueueCreate(3, sizeof(http_server_queue_message_t));

    config.core_id = HTTP_SERVER_TASK_CORE_ID;

    // Adjust the default priority to 1 less than the wifi application task
    config.task_priority = HTTP_SERVER_TASK_PRIORITY;

    // Bump up the stack size (default is 4096)
    config.stack_size = HTTP_SERVER_TASK_STACK_SIZE;

    // Increase uri handlers
    config.max_uri_handlers = 30;

    // Increase the timeout limits
    config.recv_wait_timeout = 10;
    config.send_wait_timeout = 10;

    ESP_LOGD(HTTP_TAG,
            "http_server_configure: Starting server on port: '%d' with task priority: '%d'",
            config.server_port,
            config.task_priority);


    if (httpd_start(&http_server_handle, &config) == ESP_OK) {
        // Set URI handlers
//        ESP_LOGW(HTTP_TAG, "Registering URI handler");
//        httpd_register_uri_handler(http_server_handle, &get);



        // register query handler
        httpd_uri_t jquery_js = {
                .uri = "/jquery-3.3.1.min.js",
                .method = HTTP_GET,
                .handler = http_server_jquery_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &jquery_js);

        // register index.html handler
        httpd_uri_t index_html = {
                .uri = "/",
                .method = HTTP_GET,
                .handler = http_server_index_html_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &index_html);

        // register app.css handler
        httpd_uri_t app_css = {
                .uri = "/app.css",
                .method = HTTP_GET,
                .handler = http_server_app_css_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &app_css);

        // register app.js handler
        httpd_uri_t app_js = {
                .uri = "/app.js",
                .method = HTTP_GET,
                .handler = http_server_app_js_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &app_js);

        // register config.js handler
        httpd_uri_t config_js = {
                .uri = "/config.js",
                .method = HTTP_GET,
                .handler = http_server_config_js_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &config_js);

        // register config_html handler
//        httpd_uri_t config_html = {
//                .uri = "/config",
//                .method = HTTP_GET,
//                .handler = http_server_config_html_handler,
////                .user_ctx = NULL
//        };
//        httpd_register_uri_handler(http_server_handle, &config_html);

        // register OTAupdate handler
        httpd_uri_t OTA_update = {
                .uri = "/OTAupdate",
                .method = HTTP_POST,
                .handler = http_server_OTA_update_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &OTA_update);

        // register OTAstatus handler
        httpd_uri_t OTA_status = {
                .uri = "/OTAstatus",
                .method = HTTP_POST,
                .handler = http_server_OTA_status_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &OTA_status);



        // register wifiConnect.json handler
        httpd_uri_t wifi_connect_json = {
                .uri = "/wifiConnect",
                .method = HTTP_POST,
                .handler = http_server_wifi_connect_json_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &wifi_connect_json);


        // register wifiConnectStatus.json handler
        httpd_uri_t wifi_connect_status_json = {
                .uri = "/wifiConnectStatus",
                .method = HTTP_POST,
                .handler = http_server_wifi_connect_status_json_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &wifi_connect_status_json);

        // register wifiConnectInfo.json handler
        httpd_uri_t wifi_connect_info_json = {
                .uri = "/wifiConnectInfo",
                .method = HTTP_GET,
                .handler = http_server_get_wifi_connect_info_json_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &wifi_connect_info_json);

        // register wifiDisconnect.json handler
        httpd_uri_t wifi_disconnect_json = {
                .uri = "/wifiDisconnect",
                .method = HTTP_DELETE,
                .handler = http_server_wifi_disconnect_json_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &wifi_disconnect_json);


        // register hardwareSettingsInfo.json handler
        httpd_uri_t hardware_settings_info_json = {
                .uri = "/hardwareSettingsInfo",
                .method = HTTP_GET,
                .handler = http_server_get_hardware_settings_info_json_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &hardware_settings_info_json);


        httpd_uri_t cell_configuration_data_json = {
                .uri = "/getCellConfigurationData",
                .method = HTTP_GET,
                .handler = http_server_get_cell_configuration_data_json_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &cell_configuration_data_json);

        httpd_uri_t update_cell_configuration_json = {
                .uri = "/updateCellConfiguration",
                .method = HTTP_POST,
                .handler = http_server_update_cells_configuration_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &update_cell_configuration_json);

        httpd_uri_t update_cell_configuration_status_json = {
                        .uri = "/cellConfigurationStatus",
                        .method = HTTP_POST,
                        .handler = http_server_update_cells_configuration_status_handler,
                        .user_ctx = NULL
                };
        httpd_register_uri_handler(http_server_handle, &update_cell_configuration_status_json);

        // register wifiConnect.json handler
        httpd_uri_t restart_controller_json = {
                .uri = "/restartController",
                .method = HTTP_POST,
                .handler = http_server_restart_controller_json_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &restart_controller_json);

        // register restart status handler
        httpd_uri_t restart_status = {
                .uri = "/restartUpdateStatus",
                .method = HTTP_POST,
                .handler = http_server_restart_status_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &restart_status);

        // register currentReadings
        httpd_uri_t current_reading = {
                .uri = "/currentReading",
                .method = HTTP_GET,
                .handler = http_server_get_current_readings_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &current_reading);

        // register calibrate current sensor
        httpd_uri_t calibrate_current_sensor = {
                .uri = "/calibrateCurrentSensor",
                .method = HTTP_GET,
                .handler = http_server_calibrate_current_sensor_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &calibrate_current_sensor);

        // register update cell data.
        httpd_uri_t update_cell_data = {
               .uri = "/updateCellData",
               .method = HTTP_GET,
               .handler = http_server_update_cell_data_handler,
               .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &update_cell_data);

        httpd_uri_t get_system_fault = {
               .uri = "/getSystemFault",
               .method = HTTP_GET,
               .handler = http_server_get_system_fault_handler,
               .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &get_system_fault);

        httpd_uri_t update_basic_authentication_info = {
                .uri = "/basicAuthentication",
                .method = HTTP_POST,
                .handler = http_server_update_basic_authentication_info_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &update_basic_authentication_info);

        // register restart status handler
        httpd_uri_t user_password_status = {
                .uri = "/userPasswordUpdateStatus",
                .method = HTTP_POST,
                .handler = http_server_user_password_status_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &user_password_status);

        // register CellPlot.html handler
        httpd_uri_t cellplot_html = {
                .uri = "/CellPlot.html",
                .method = HTTP_GET,
                .handler = http_server_cellplot_html_handler,
                .user_ctx = NULL
        };
        httpd_register_uri_handler(http_server_handle, &cellplot_html);

        httpd_register_basic_auth(http_server_handle);

        return http_server_handle;
    }

    ESP_LOGW(HTTP_TAG, "Error starting http_server_handle!");
    return NULL;
}


void http_init(void)
{
    static httpd_handle_t server = NULL;
    char *pSerial = CtrlMngrGetDeviceSrn();

    strcat(m_DeviceInfo, pSerial);

    /* Start the server for the first time */
    server = start_webserver();
}

BaseType_t http_server_monitor_send_message(http_server_message_e msgID)
{
    http_server_queue_message_t msg;
    msg.msgID = msgID;
    return xQueueSend(s_http_server_monitor_queue_handle, &msg, portMAX_DELAY);
}

void http_server_update_reset_callback(void *arg)
{
    ESP_LOGW(HTTP_TAG, "http_server_update_reset_callback: Timer timed-out, restarting device");
    esp_restart();
}


