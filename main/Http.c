/*
 * Http.c
 *
 *  Created on: 29 Mar 2022
 *      Author: Ryan.Thomas
 */

#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_system.h>
#include <nvs_flash.h>
#include <sys/param.h>
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_eth.h"
#include "esp_tls_crypto.h"
#include <esp_http_server.h>

#include "Http.h"
#include "ProcessCommand.h"
#include "Connect.h"

/* A simple example that demonstrates how to create GET and POST
 * handlers for the web server.
 */

#define CELLBUFFERTRANSMITSIZE                   30

uint8_t mac[6];
char device_info[55] = "Socius Technology BCM V4 - Serial number: ";
char *m_DeviceSerialNumber;
char m_Serial[13];

static const char *HTTP_TAG = "HTTP";

#if CONFIG_ESP_BASIC_AUTH

typedef struct {
    char    *username;
    char    *password;
} basic_auth_info_t;

#define HTTPD_401      "401 UNAUTHORIZED"           /*!< HTTP Response 401 */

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

        buf_len = httpd_req_get_url_query_len(req) + 1;
        ESP_LOGI(HTTP_TAG, "Query length => %d", buf_len);

        if (buf_len > 1) {
            querybuf = malloc(buf_len);
            if (httpd_req_get_url_query_str(req, querybuf, buf_len) == ESP_OK)
            {
                ESP_LOGI(HTTP_TAG, "Found URL query => %s", querybuf);
                char command[4];
                char param1[5];
                char param2[5];
                char param3[5];
                /* Get value of expected key from query string */
                if (httpd_query_key_value(querybuf, "command", command, sizeof(command)) == ESP_OK)
                {
                    ESP_LOGI(HTTP_TAG, "Found URL query parameter: command = %s", command);
                }
                if (httpd_query_key_value(querybuf, "param1", param1, sizeof(param1)) == ESP_OK)
                {
                    ESP_LOGI(HTTP_TAG, "Found URL query parameter 1 = %s", param1);
                } else {
                    param1[0] = NULL;
                }
                if (httpd_query_key_value(querybuf, "param2", param2, sizeof(param2)) == ESP_OK)
                {
                    ESP_LOGI(HTTP_TAG, "Found URL query parameter 2 = %s", param2);
                } else {
                    param2[0] = NULL;
                }
                if (httpd_query_key_value(querybuf, "param3", param3, sizeof(param3)) == ESP_OK)
                {
                    ESP_LOGI(HTTP_TAG, "Found URL query parameter 3 = %s", param3);
                } else {
                    param3[0] = NULL;
                }

                int count = asprintf(&commandLine,"%s %s %s %s\r\n", command, param1, param2, param3);
                ESP_LOGI(HTTP_TAG, "CommandLine = %s", commandLine);
                ESP_LOGI(HTTP_TAG, "count = %d", count);
                ProcessCommandLine(commandLine);
                ESP_LOGI(HTTP_TAG, "Command Result = %s", m_CommandResult);
                httpd_resp_send(req, m_CommandResult, strlen(m_CommandResult));
            }
            free(querybuf);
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
        httpd_resp_send(req, device_info, strlen(device_info));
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
                    int count = snprintf(commandLine, CELLBUFFERTRANSMITSIZE, "%s %s\r\n", command, cellId);
                    ESP_LOGI(HTTP_TAG, "CommandLine = %s", commandLine);
                    ProcessCommandLine(commandLine);
                    ESP_LOGI(HTTP_TAG, "Command Result = %s", m_CommandResult);
                    httpd_resp_send(req, m_CommandResult, strlen(m_CommandResult));
                } else {
                    //ESP_LOGI(HTTP_TAG, "Command Result = %s", m_CommandResult);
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
    }
    /* For any other URI send 404 and close socket */
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Some 404 error message");
    return ESP_FAIL;
}

static void httpd_register_basic_auth(httpd_handle_t server)
{
    basic_auth_info_t *basic_auth_info = calloc(1, sizeof(basic_auth_info_t));
    if (basic_auth_info) {
        basic_auth_info->username = CONFIG_ESP_BASIC_AUTH_USERNAME;
        basic_auth_info->password = CONFIG_ESP_BASIC_AUTH_PASSWORD;

        device.user_ctx = basic_auth_info;
        httpd_register_uri_handler(server, &device);
        api.user_ctx = basic_auth_info;
        httpd_register_uri_handler(server, &api);
        cell.user_ctx = basic_auth_info;
        httpd_register_uri_handler(server, &cell);
        file.user_ctx = basic_auth_info;
        httpd_register_uri_handler(server, &file);
        /* Register the custom error handler */
        //httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, http_404_error_handler);
    }
}
#endif

/* An HTTP GET handler */
static esp_err_t get_handler(httpd_req_t *req)
{
    /* Send response with body set as the
     * string passed in user context*/
    const char *resp_str = (const char*) req->user_ctx;
    httpd_resp_send(req, resp_str, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static const httpd_uri_t get = {
    .uri       = "/",
    .method    = HTTP_GET,
    .handler   = get_handler,
    .user_ctx  = "Socius Technology - BCM V4"
};

static httpd_handle_t start_webserver(void)
{
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;

    // Start the httpd server
    ESP_LOGI(HTTP_TAG, "Starting server on port: '%d'", config.server_port);
    if (httpd_start(&server, &config) == ESP_OK) {
        // Set URI handlers
        ESP_LOGI(HTTP_TAG, "Registering URI handler");
        httpd_register_uri_handler(server, &get);
        #if CONFIG_ESP_BASIC_AUTH
        httpd_register_basic_auth(server);
        #endif
        return server;
    }

    ESP_LOGI(HTTP_TAG, "Error starting server!");
    return NULL;
}

static void stop_webserver(httpd_handle_t server)
{
    // Stop the httpd server
    httpd_stop(server);
}

static void disconnect_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    httpd_handle_t* server = (httpd_handle_t*) arg;
    if (*server) {
        ESP_LOGI(HTTP_TAG, "Stopping webserver");
        stop_webserver(*server);
        *server = NULL;
    }
}

static void connect_handler(void* arg, esp_event_base_t event_base,
                            int32_t event_id, void* event_data)
{
    httpd_handle_t* server = (httpd_handle_t*) arg;
    if (*server == NULL) {
        ESP_LOGI(HTTP_TAG, "Starting webserver");
        *server = start_webserver();
    }
}


void http_init(void)
{
    static httpd_handle_t server = NULL;

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_efuse_mac_get_default(mac));
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA ));
    //ESP_LOGI(HTTP_TAG, "Mac Address: %02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    snprintf(m_Serial, 13,"%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5] );
    m_DeviceSerialNumber = m_Serial;
    strcat(device_info, m_Serial);
    ESP_LOGI(HTTP_TAG, "Mac Address: %s", m_Serial);

    /* This helper function configures Wi-Fi or Ethernet, as selected in menuconfig.
     * Read "Establishing Wi-Fi or Ethernet Connection" section in
     * examples/protocols/README.md for more information about this function.
     */
    ESP_ERROR_CHECK(connect());

    /* Register event handlers to stop the server when Wi-Fi or Ethernet is disconnected,
     * and re-start it upon connection.
     */
#ifdef CONFIG_ESP_CONNECT_WIFI
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &connect_handler, &server));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &disconnect_handler, &server));
#endif // CONFIG_ESP_CONNECT_WIFI
#ifdef CONFIG_ESP_CONNECT_ETHERNET
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, &connect_handler, &server));
    ESP_ERROR_CHECK(esp_event_handler_register(ETH_EVENT, ETHERNET_EVENT_DISCONNECTED, &disconnect_handler, &server));
#endif // CONFIG_ESP_CONNECT_ETHERNET

    /* Start the server for the first time */
    server = start_webserver();
}

char *GetDeviceSerialNumber()
{
    return m_DeviceSerialNumber;
}


