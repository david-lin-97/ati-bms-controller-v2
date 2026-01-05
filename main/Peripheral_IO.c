/*
 * Peripherals.c
 *
 *  Created on: 14 Mar 2022
 *      Author: Marc.Lozarita
 */


#include "Peripheral_IO.h"
#include "ExternalPairingProcess.h"
#include "PairingProcess.h"
#include "esp_intr_alloc.h"
#include "Wifi.h"
#include "esp_timer.h"
#include "Flash.h"
#include "ControlManager.h"
#include "app_nvs.h"
#include <inttypes.h>

#include "ProcessCommand.h"

#define ESP_INTR_FLAG_DEFAULT                0
#define BUTTON_PRESSED_TIMER_RESET           3000000 //(microsec)
#define BUTTON_PRESSED_RESET_ALL             7
#define BUTTON_PRESSED_RESET_WIFI_AP         3
#define BUTTON_LONG_PRESS_DURATION           4000000 // 4 seconds in microseconds
#define BUTTON_DEBOUNCE_TIME 50000 // 50ms in microseconds

#define BUTTON_TASK_STACK_SIZE 4096
static TaskHandle_t s_button_task_handle = NULL;
static QueueHandle_t s_button_evt_queue = NULL;

typedef enum {
    BUTTON_EVT_LONG_PRESS,
    BUTTON_EVT_SHORT_PRESS
} button_evt_type_t;

uint32_t m_IO_Num;
static QueueHandle_t m_gpio_evt_queue = NULL;
static const char *GPIO_TAG = "PERIPHERAL_IO";
extern uint8_t g_external_pairing_signal_status;
uint8_t mButtonPressedCntr;

static bool s_timer_running = false;

static uint64_t s_button_press_time = 0; // Static variable to store button press time

/**
 * ESP32 timer configuration passed to esp_timer_create.
 */
const esp_timer_create_args_t button_reset_timer_args = {
        .callback = &button_pressed_time_out_callback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "mWifiResetBtn"
};

esp_timer_handle_t mWifiResetHanlder;

static void checkPowerDownDetection(){
    if (IS_DOWN_PORT_DETECTED()){
        ESP_LOGW(GPIO_TAG,"Down port detected. Enabling EN_PWR_DWN_PORT and Disabling AUTO_TERN");
        vTaskDelay(5000/portTICK_PERIOD_MS);
        PWR_DWN_PORT_ENABLE();
        AUTO_TERN_DISABLE();
    } else {
        ESP_LOGW(GPIO_TAG,"Down port not detected. Disabling EN_PWR_DWN_PORT and Enabling AUTO_TERN");
        PWR_DWN_PORT_DISABLE();
        AUTO_TERN_ENABLE();
    }
}

static void IRAM_ATTR gpio_isr_handler(void* arg)
{
    uint32_t gpio_num = (uint32_t) arg;
    xQueueSendFromISR(m_gpio_evt_queue, &gpio_num, NULL);
}


static void button_event_task(void *arg)
{
    button_evt_type_t evt_type;
    
    for (;;) {
        if (xQueueReceive(s_button_evt_queue, &evt_type, portMAX_DELAY)) {
            switch (evt_type) {
                case BUTTON_EVT_LONG_PRESS:
                    ESP_LOGI(GPIO_TAG, "Processing long press in button task");
                    // Directly call the pairing function instead of using ProcessCommandLine
                    pairing_app_send_message(PAIRING_STARTED);
                    resume_pairing_task();
                    break;
                case BUTTON_EVT_SHORT_PRESS:
                    // Handle short press if needed
                    break;
            }
        }
    }
}


void CheckForGpioInterrupts(){

	static uint64_t button_press_time = 0; // Store press time for long press detection
    
    if(xQueueReceive(m_gpio_evt_queue, &m_IO_Num, portMAX_DELAY)) {

//      printf("GPIO[%d] intr, val: %d\n", m_IO_Num, gpio_get_level(m_IO_Num));
//        ESP_LOGW(GPIO_TAG,"GPIO[%d] intr, val: %d\n", m_IO_Num, gpio_get_level(m_IO_Num));
        switch (m_IO_Num)
        {
            case GPIO_POLL_IN:
                if (IS_POLL_IN_DETECTED() == LOW){
                    ESP_LOGW(GPIO_TAG,"Interrupt POLL IN Detected. Start Pairing...");
                    g_external_pairing_signal_status |= EXTERNAL_PAIRING_SIGNAL_DETECTED;
                    resume_external_pairing_task();
                    external_pairing_app_send_message(EXTERNAL_PAIRING_DETECTED);
                }
                break;

            case GPIO_DWN_PORT_DET:
                checkPowerDownDetection();
                break;

			case GPIO_PAIRING_HARD_RST_BTN:
			    if (gpio_get_level(GPIO_PAIRING_HARD_RST_BTN) == LOW){
			        // Button pressed - record the start time
			        s_button_press_time = esp_timer_get_time();
			        mButtonPressedCntr++;
			        ESP_LOGW(GPIO_TAG,"PAIRING BUTTON Pressed. mbuttonPressedCntr : %d",mButtonPressedCntr);
			        if (mButtonPressedCntr == 1){
			            if (s_timer_running) {
			                ESP_ERROR_CHECK(esp_timer_stop(mWifiResetHanlder));
			            }
			            ESP_ERROR_CHECK(esp_timer_create(&button_reset_timer_args, &mWifiResetHanlder));
			            ESP_ERROR_CHECK(esp_timer_start_once(mWifiResetHanlder, BUTTON_PRESSED_TIMER_RESET));
			            s_timer_running = true;
			        } else {
			            if (s_timer_running) {
			                ESP_ERROR_CHECK(esp_timer_stop(mWifiResetHanlder));
			            }
			            ESP_ERROR_CHECK(esp_timer_start_once(mWifiResetHanlder, BUTTON_PRESSED_TIMER_RESET));
			            s_timer_running = true;
			        }
			    } else {
			        // Button released - check if it was a long press
			        int64_t press_duration = esp_timer_get_time() - s_button_press_time;
			        ESP_LOGI(GPIO_TAG, "Button released after %lld microseconds", press_duration);
			        if (press_duration >= BUTTON_LONG_PRESS_DURATION) {
			            ESP_LOGW(GPIO_TAG, "Long press detected. Triggering pairing.");
			            button_evt_type_t evt = BUTTON_EVT_LONG_PRESS;
    					xQueueSend(s_button_evt_queue, &evt, 0);
			            //CommandStartPair();
			            // Stop the timer if it's running
			            if (s_timer_running) {
			                esp_err_t err = esp_timer_stop(mWifiResetHanlder);
			                if (err == ESP_OK) {
			                    s_timer_running = false;
			                } else if (err != ESP_ERR_INVALID_STATE) {
			                    ESP_ERROR_CHECK(err);
			                }
			            }
			            // Trigger pairing function
			            ESP_LOGI(GPIO_TAG, "Calling pairing_app_send_message(PAIRING_STARTED)");
			            //pairing_app_send_message(PAIRING_STARTED);
			            // Reset press counter
			            mButtonPressedCntr = 0;
			        }
			    }
			    break;

            default:
                //ESP_LOGE(GPIO_TAG,"Invalid gpio port. %d",m_IO_Num);
                ESP_LOGE(GPIO_TAG,"Invalid gpio port. %"PRId32,m_IO_Num);
                break;
        }
    }
}

void GpioInit()
{
    esp_log_level_set(GPIO_TAG, ESP_LOG_INFO);

    gpio_reset_pin(GPIO_PAIR_ACK);
    gpio_reset_pin(GPIO_ESP_GREEN);
    gpio_reset_pin(GPIO_ESP_RED);

    gpio_reset_pin(GPIO_PAIRING_HARD_RST_BTN);

    gpio_reset_pin(GPIO_nEN_RS232);
    gpio_reset_pin(GPIO_ERR_CELL_LOOP);
    gpio_reset_pin(GPIO_AUTO_TERN);

    gpio_reset_pin(GPIO_IO_INPUT1);
    //gpio_reset_pin(GPIO_IO_OUTPUT1);
    //gpio_reset_pin(GPIO_IO_OUTPUT2);
    gpio_reset_pin(GPIO_POLL_OUT);

    gpio_reset_pin(GPIO_DWN_PORT_DET);
    gpio_reset_pin(GPIO_EN_PWR_DWN_PORT);


    gpio_set_direction(GPIO_EN_PWR_DWN_PORT, GPIO_MODE_OUTPUT);
//    gpio_set_direction(GPIO_DWN_PORT_DET, GPIO_MODE_INPUT);

    gpio_set_direction(GPIO_PAIR_ACK, GPIO_MODE_OUTPUT);
    // See https://github.com/espressif/esp-idf/pull/1740/commits/3ef8467eaa0d54ad472452f40e4a06c566916838
    gpio_set_direction(GPIO_ESP_GREEN, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_direction(GPIO_ESP_RED, GPIO_MODE_INPUT_OUTPUT);

    gpio_set_direction(GPIO_PAIRING_HARD_RST_BTN, GPIO_MODE_INPUT);
    gpio_set_direction(GPIO_nEN_RS232, GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_AUTO_TERN, GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_IO_OUTPUT1, GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_IO_OUTPUT2, GPIO_MODE_OUTPUT);

    gpio_set_direction(GPIO_ERR_CELL_LOOP, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_direction(GPIO_IO_INPUT1, GPIO_MODE_INPUT);

    gpio_set_direction(GPIO_POLL_OUT, GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_POLL_OUT, LOW);

    // Set the pair ack pin to low
    gpio_set_level(GPIO_PAIR_ACK, HIGH);

    //zero-initialize the config structure for interrupts.
    gpio_config_t pollin_conf = {};
    //interrupt of rising edge
    pollin_conf.intr_type = GPIO_INTR_POSEDGE;
    //bit mask of the pins
    pollin_conf.pin_bit_mask = GPIO_POLL_IN_SEL;
    //set as input mode
    pollin_conf.mode = GPIO_MODE_INPUT;
    //enable pull-up mode
    pollin_conf.pull_up_en = 1;
    gpio_config(&pollin_conf);

    //zero-initialize the config structure for interrupts.
    gpio_config_t dwn_port_det_conf = {};
    //interrupt of rising edge
    dwn_port_det_conf.intr_type = GPIO_INTR_POSEDGE;
    //bit mask of the pins
    dwn_port_det_conf.pin_bit_mask = GPIO_DWN_PORT_SEL;
    //set as input mode
    dwn_port_det_conf.mode = GPIO_MODE_INPUT;
    //enable pull-up mode
    dwn_port_det_conf.pull_up_en = 1;
    gpio_config(&dwn_port_det_conf);


    gpio_config_t reset_wifi_btn_conf = {};
    reset_wifi_btn_conf.intr_type = GPIO_INTR_ANYEDGE; //GPIO_INTR_NEGEDGE;
    reset_wifi_btn_conf.pin_bit_mask = GPIO_PAIRING_HARD_RST_BTN_SEL;
    reset_wifi_btn_conf.mode = GPIO_MODE_INPUT;
    reset_wifi_btn_conf.pull_up_en = 1;
    gpio_config(&reset_wifi_btn_conf);

    //change gpio intrrupt type
    gpio_set_intr_type(GPIO_POLL_IN, GPIO_INTR_NEGEDGE);
    gpio_set_intr_type(GPIO_DWN_PORT_DET, GPIO_INTR_ANYEDGE);
    gpio_set_intr_type(GPIO_PAIRING_HARD_RST_BTN, GPIO_INTR_ANYEDGE);
//    gpio_set_intr_type(GPIO_PAIRING_BTN, GPIO_INTR_NEGEDGE);

    //create a queue to handle gpio event from isr
    m_gpio_evt_queue = xQueueCreate(10, sizeof(uint32_t));

    // Initialize the gpio ports for serial communication
    RS232_DISABLE();
    AUTO_TERN_DISABLE();
    ERR_CELL_LOOP_DISABLE();

    LED_ALARM_ON();
    LED_STATUS_ON();
    vTaskDelay(1000/portTICK_PERIOD_MS);
    LED_ALARM_OFF();
    LED_STATUS_OFF();

    checkPowerDownDetection();

    mButtonPressedCntr = 0;
    s_timer_running = false;
    
    // Create button event queue
	s_button_evt_queue = xQueueCreate(5, sizeof(button_evt_type_t));
	
	// Create button task
	xTaskCreate(button_event_task, "button_task", BUTTON_TASK_STACK_SIZE, NULL, 5, &s_button_task_handle);
}

void InstallIsrService(){
    ESP_LOGI(GPIO_TAG,"InstallIsrService");
    //install gpio isr service
    gpio_install_isr_service(ESP_INTR_FLAG_DEFAULT);
    //hook isr handler for specific gpio pin
    gpio_isr_handler_add(GPIO_POLL_IN, gpio_isr_handler, (void*) GPIO_POLL_IN);
    gpio_isr_handler_add(GPIO_DWN_PORT_DET, gpio_isr_handler, (void*) GPIO_DWN_PORT_DET);
    gpio_isr_handler_add(GPIO_PAIRING_HARD_RST_BTN, gpio_isr_handler, (void*) GPIO_PAIRING_HARD_RST_BTN);


    //remove isr handler for gpio number.
    gpio_isr_handler_remove(GPIO_POLL_IN);
    gpio_isr_handler_remove(GPIO_DWN_PORT_DET);
    gpio_isr_handler_remove(GPIO_PAIRING_HARD_RST_BTN);

    //hook isr handler for specific gpio pin again
    gpio_isr_handler_add(GPIO_POLL_IN, gpio_isr_handler, (void*) GPIO_POLL_IN);
    gpio_isr_handler_add(GPIO_DWN_PORT_DET, gpio_isr_handler, (void*) GPIO_DWN_PORT_DET);
    gpio_isr_handler_add(GPIO_PAIRING_HARD_RST_BTN, gpio_isr_handler, (void*) GPIO_PAIRING_HARD_RST_BTN);

    //printf("Minimum free heap size: % bytes\n" PRIu32, esp_get_minimum_free_heap_size());
    //ESP_LOGI(GPIO_TAG,"Minimum free heap size: % bytes\n"PRIu32, esp_get_minimum_free_heap_size());
}

void button_pressed_time_out_callback(void *arg)
{
    s_timer_running = false;
    
    switch(mButtonPressedCntr){
    case BUTTON_PRESSED_RESET_WIFI_AP:
        ESP_LOGW(GPIO_TAG, "Resetting wifi back to Access Point.");
        wifi_app_send_message(WIFI_APP_MSG_USER_REQUESTED_STA_DISCONNECT);
        app_nvs_clear_basic_auth_info();
        CtrlMngrRestartController();
        break;

    case BUTTON_PRESSED_RESET_ALL:
        ESP_LOGW(GPIO_TAG,"Erasing all NVM data.");
        wifi_app_send_message(WIFI_APP_MSG_USER_REQUESTED_STA_DISCONNECT);

        if (FlashEraseAllConfiguration() != ESP_OK ){
            ESP_LOGE(GPIO_TAG,"Failed to erase all configurations.");
        }
        CtrlMngrRestartController();
        break;
    default:
        break;
    }

    ESP_LOGW(GPIO_TAG, "Button pressed time out callback. Resetting mbuttonPressedCntr to 0");
    mButtonPressedCntr = 0;
}



