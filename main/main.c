#include "freertos/FreeRTOS.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_event_loop.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "hal/uart_hal.h"
#include "esp_log.h"

//Application include files
#include "ProcessCommand.h"

/* GPIO define related variables*/
#define GPIO_OUTPUT_IO_0                         (GPIO_NUM_41)
#define GPIO_OUTPUT_IO_1                         (GPIO_NUM_40)
#define GPIO_OUTPUT_PIN_SEL                      ((1ULL<<GPIO_OUTPUT_IO_0) | (1ULL<<GPIO_OUTPUT_IO_1))

#define GPIO_INPUT_IO_0                          (GPIO_NUM_42)
#define GPIO_INPUT_IO_1                          (GPIO_NUM_39)
#define GPIO_INPUT_PIN_SEL                       ((1ULL<<GPIO_INPUT_IO_0) | (1ULL<<GPIO_INPUT_IO_1))

#define ESP_INTR_FLAG_DEFAULT                    0

/* UART define related variables*/
#define MSP_UART_NUM UART_NUM_0

#define MSP_TXD_PIN                              (GPIO_NUM_43)
#define MSP_RXD_PIN                              (GPIO_NUM_44)

//#define MSP_TXD_PIN                              (GPIO_NUM_4)
//#define MSP_RXD_PIN                              (GPIO_NUM_5)

#define RX_BUFFER_SIZE                           (1024)
#define TX_BUFFER_SIZE                           (1024)
/* UART define related variables*/


typedef enum {
	UART_MSP,
	UART_BPU,
	UART_CELLS
} UART;


static xQueueHandle gpio_evt_queue = NULL;
static intr_handle_t handle_console;
static QueueHandle_t uart0_queue;
static const char *UART_INTERUPT_TAG = "UART_INTERUPT_TASK";

int command_recieved = 0;
int msp_uart_rx_index;
int msp_uart_rx_length;
static char rxBuffer[UART_MSP][RX_BUFFER_SIZE];

char msp_uart_rx_string[80];

esp_err_t event_handler(void *ctx, system_event_t *event)
{
    return ESP_OK;
}

static void IRAM_ATTR gpio_isr_handler(void* arg)
{
    uint32_t gpio_num = (uint32_t) arg;
    xQueueSendFromISR(gpio_evt_queue, &gpio_num, NULL);
}

static void uart_intr_handle(void *arg)
{
	uint16_t rx_fifo_len, status;
	uint16_t i = 0;

	status = UART0.int_st.val;             // read UART interrupt Status
	rx_fifo_len = UART0.status.rxfifo_cnt; // read number of bytes in UART buffer

//	ESP_EARLY_LOGI(UART_INTERUPT_TAG,"ENTERING THE INTERRUPT: %d", rx_fifo_len);


	rxBuffer[UART_MSP][i] = UART0.fifo.val;
	int* ch = &rxBuffer[UART_MSP][i];

	CommandCharacter(*ch);

//	msp_uart_rx_string[msp_uart_rx_index] = rxBuffer[UART_MSP][i]; // Add that character to the string
//	uart_write_bytes(MSP_UART_NUM,  (uint8_t *) ch, 1); // write the character to the terminal

//	while(rx_fifo_len){
//
//		ESP_EARLY_LOGI(UART_INTERUPT_TAG,"Rx FIFO LEN LOOP");
//		rxBuffer[UART_MSP][i] = UART0.fifo.val; // read all bytes
//		rx_fifo_len--;
//		if (rxBuffer[UART_MSP][i] == 8 || rxBuffer[UART_MSP][i] == 127) // If Backspace or del
//		{
//			ESP_EARLY_LOGI(UART_INTERUPT_TAG,"Backspace or del"); //just a print to indicate we recieved the end of the command
//
//			msp_uart_rx_index--;
//			if (msp_uart_rx_index < 0) {
//				msp_uart_rx_index = 0;
//			}
//		}
//		else if (rxBuffer[UART_MSP][i] == '\n' || rxBuffer[UART_MSP][i] == '\r') // If Enter
//		{
//			ESP_EARLY_LOGI(UART_INTERUPT_TAG,"Carriage return"); //just a print to indicate we recieved the end of the command
//
//			msp_uart_rx_string[msp_uart_rx_index] = 0;
//			msp_uart_rx_length = msp_uart_rx_index;
//			uart_write_bytes(MSP_UART_NUM, (uint8_t *) msp_uart_rx_string, msp_uart_rx_index); // write the character to the terminal
//			uart_write_bytes(MSP_UART_NUM, (uint8_t *) "\r\n", 2);
//			uart_write_bytes(MSP_UART_NUM, (uint8_t *) ">", 1);
//
//			msp_uart_rx_index = 0;
//			command_recieved = 1;
//
//		}
//		else
//		{
//			int* ch = &rxBuffer[UART_MSP][i];
//			//ESP_EARLY_LOGI(UART_INTERUPT_TAG,"%c", rxBuffer[UART_MSP][i]); //just a print to indicate we recieved a character
//			msp_uart_rx_string[msp_uart_rx_index] = rxBuffer[UART_MSP][i]; // Add that character to the string
//			uart_write_bytes(MSP_UART_NUM,  (uint8_t *) ch, 1); // write the character to the terminal
//
//			msp_uart_rx_index++;
//			if (msp_uart_rx_index > 80) // User typing too much, we can't have commands that big
//			{
//				msp_uart_rx_index = 0;
//				for (uint16_t k = 0; k < 80; k++) msp_uart_rx_string[k] = 0; // Clear the string buffer
//			}
//		}
//		i++;
//	}

	uart_flush(MSP_UART_NUM);

	ESP_ERROR_CHECK(uart_clear_intr_status(MSP_UART_NUM, UART_RXFIFO_FULL_INT_CLR|UART_RXFIFO_TOUT_INT_CLR));

}


static void gpio_task_example(void* arg)
{
    uint32_t io_num;
    for(;;) {
        if(xQueueReceive(gpio_evt_queue, &io_num, portMAX_DELAY)) {
            printf("GPIO[%d] intr, val: %d\n", io_num, gpio_get_level(io_num));
        }
    }
}




void gpio_init(){

    //zero-initialize the config structure.
    gpio_config_t io_conf = {};
    //disable interrupt
    io_conf.intr_type = GPIO_INTR_DISABLE;
    //set as output mode
    io_conf.mode = GPIO_MODE_OUTPUT;
    //bit mask of the pins that you want to set,e.g.GPIO18/19
    io_conf.pin_bit_mask = GPIO_OUTPUT_PIN_SEL;
    //disable pull-down mode
    io_conf.pull_down_en = 0;
    //disable pull-up mode
    io_conf.pull_up_en = 0;
    //configure GPIO with the given settings
    gpio_config(&io_conf);

    //interrupt of rising edge
    io_conf.intr_type = GPIO_INTR_POSEDGE;
    //bit mask of the pins, use GPIO4/5 here
    io_conf.pin_bit_mask = GPIO_INPUT_PIN_SEL;
    //set as input mode
    io_conf.mode = GPIO_MODE_INPUT;
    //enable pull-up mode
    io_conf.pull_up_en = 1;
    gpio_config(&io_conf);

    //change gpio interrupt type for one pin
    gpio_set_intr_type(GPIO_INPUT_IO_0, GPIO_INTR_ANYEDGE);

    //create a queue to handle gpio event from isr
    gpio_evt_queue = xQueueCreate(10, sizeof(uint32_t));
    //start gpio task
    xTaskCreate(gpio_task_example, "gpio_task_example", 2048, NULL, 10, NULL);


    //install gpio isr service
    gpio_install_isr_service(ESP_INTR_FLAG_DEFAULT);
    //hook isr handler for specific gpio pin
    gpio_isr_handler_add(GPIO_INPUT_IO_0, gpio_isr_handler, (void*) GPIO_INPUT_IO_0);
    //hook isr handler for specific gpio pin
    gpio_isr_handler_add(GPIO_INPUT_IO_1, gpio_isr_handler, (void*) GPIO_INPUT_IO_1);

    //remove isr handler for gpio number.
    gpio_isr_handler_remove(GPIO_INPUT_IO_0);
    //hook isr handler for specific gpio pin again
    gpio_isr_handler_add(GPIO_INPUT_IO_0, gpio_isr_handler, (void*) GPIO_INPUT_IO_0);

    printf("Minimum free heap size: %d bytes\n", esp_get_minimum_free_heap_size());
}




void uart_init(void) {

    esp_log_level_set(UART_INTERUPT_TAG, ESP_LOG_INFO);

    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };

    ESP_ERROR_CHECK(uart_param_config(MSP_UART_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(MSP_UART_NUM, MSP_TXD_PIN, MSP_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    uart_intr_config_t uart_intr = {
        .intr_enable_mask = UART_INTR_RXFIFO_TOUT | UART_INTR_RXFIFO_FULL,
        .rxfifo_full_thresh = 120,
        .rx_timeout_thresh = 2,
    };
    ESP_ERROR_CHECK(uart_intr_config(MSP_UART_NUM, &uart_intr));

    // Setup UART in rs485 half duplex mode
    //ESP_ERROR_CHECK(uart_set_mode(MSP_UART_NUM, UART_MODE_RS485_HALF_DUPLEX));
    //ESP_ERROR_CHECK(uart_set_mode(MSP_UART_NUM, UART_MODE_UART));

    ESP_ERROR_CHECK(uart_driver_install(MSP_UART_NUM, RX_BUFFER_SIZE, 0, 1, &uart0_queue, 0));
    //ESP_ERROR_CHECK(uart_driver_install(MSP_UART_NUM, RX_BUFFER_SIZE * 2, RX_BUFFER_SIZE * 2, 0, &uart0_queue, 0));

    // release the pre registered UART handler/subroutine
	ESP_ERROR_CHECK(uart_isr_free(MSP_UART_NUM));

	//ESP_ERROR_CHECK(uart_enable_intr_mask(MSP_UART_NUM, UART_RXFIFO_FULL_INT_ENA));

	//ESP_ERROR_CHECK(uart_set_rx_full_threshold(MSP_UART_NUM, 1));
	// register new UART subroutine
	ESP_ERROR_CHECK(uart_isr_register(MSP_UART_NUM, uart_intr_handle, NULL, ESP_INTR_FLAG_SHARED, &handle_console));

	//ESP_ERROR_CHECK(uart_disable_tx_intr(MSP_UART_NUM));

	// enable RX interrupt
	ESP_ERROR_CHECK(uart_enable_rx_intr(MSP_UART_NUM));
	//ESP_ERROR_CHECK(uart_set_rx_timeout(MSP_UART_NUM, 20));


}

//bool TransmitUartMsg(uint8_t* pData, size_t size){
//
//	uart_write_bytes(MSP_UART_NUM,  (uint8_t *) pData, size); // write the character to the terminal
//	return true;
//}




void app_main(void)
{
	command_recieved = 0;
    nvs_flash_init();
    tcpip_adapter_init();
    ESP_ERROR_CHECK( esp_event_loop_init(event_handler, NULL) );
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK( esp_wifi_init(&cfg) );
    ESP_ERROR_CHECK( esp_wifi_set_storage(WIFI_STORAGE_RAM) );
    ESP_ERROR_CHECK( esp_wifi_set_mode(WIFI_MODE_STA) );
    wifi_config_t sta_config = {
        .sta = {
            .ssid = CONFIG_ESP_WIFI_SSID,
            .password = CONFIG_ESP_WIFI_PASSWORD,
            .bssid_set = false
        }
    };


    ESP_ERROR_CHECK( esp_wifi_set_config(WIFI_IF_STA, &sta_config) );
    ESP_ERROR_CHECK( esp_wifi_start() );
    ESP_ERROR_CHECK( esp_wifi_connect() );

//    gpio_set_direction(GPIO_NUM_4, GPIO_MODE_OUTPUT);
    int level = 0;

    gpio_init();

    uart_init();

    ProcessCommandInit();

    while (true) {
//        gpio_set_level(GPIO_NUM_4, level);
//        level = !level;
//    	ProcessCommand();
        vTaskDelay(300 / portTICK_PERIOD_MS);
    }
}























//#include "freertos/FreeRTOS.h"
//#include "esp_wifi.h"
//#include "esp_system.h"
//#include "esp_event.h"
//#include "esp_event_loop.h"
//#include "nvs_flash.h"
//#include "driver/gpio.h"
//
//
//void app_main(void)
//{
//
//
//    while (true) {
//
//        vTaskDelay(300 / portTICK_PERIOD_MS);
//    }
//}

