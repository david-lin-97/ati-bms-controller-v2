#ifndef NET_LOGGING_H_
#define NET_LOGGING_H_


#include "esp_system.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "mqtt_client.h"


typedef struct {
    uint16_t port;
    char ipv4[20]; // xxx.xxx.xxx.xxx
    char url[64]; // mqtt://iot.eclipse.org
    char topic[64];
    TaskHandle_t taskHandle;
} PARAMETER_t;

//#define xBufferSizeBytes           1024
#define xItemSize               256

int logging_vprintf( const char *fmt, va_list l );
esp_err_t udp_logging_init(char *ipaddr, unsigned long port, int16_t enableStdout);
esp_err_t tcp_logging_init(char *ipaddr, unsigned long port, int16_t enableStdout);
esp_err_t mqtt_logging_init(char *url, char *topic, int16_t enableStdout);
esp_err_t http_logging_init(char *url, int16_t enableStdout);
void mqtt_pub(void *pvParameters);
#endif /* NET_LOGGING_H_ */
