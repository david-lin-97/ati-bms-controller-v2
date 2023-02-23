/*
 * Peripherals.c
 *
 *  Created on: 14 Mar 2022
 *      Author: Marc.Lozarita
 */


#include "Peripheral_IO.h"
#include "ExternalPairingProcess.h"
#include "esp_intr_alloc.h"

#define ESP_INTR_FLAG_DEFAULT 0

uint32_t m_IO_Num;
static xQueueHandle m_gpio_evt_queue = NULL;
static const char *PERIPHERAL_IO_TAG = "PERIPHERAL_IO";
extern uint8_t g_ExternalDevicePairingStatus;

static void checkPowerDownDetection(){
    if (IS_DOWN_PORT_DETECTED()){
        ESP_LOGW(PERIPHERAL_IO_TAG,"Down port detected. Enabling EN_PWR_DWN_PORT and Disabling AUTO_TERN");
        PWR_DWN_PORT_ENABLE();
        AUTO_TERN_DISABLE();
    } else {
        ESP_LOGW(PERIPHERAL_IO_TAG,"Down port not detected. Disabling EN_PWR_DWN_PORT and Enabling AUTO_TERN");
        PWR_DWN_PORT_DISABLE();
        AUTO_TERN_ENABLE();
    }
}

static void IRAM_ATTR gpio_isr_handler(void* arg)
{
    uint32_t gpio_num = (uint32_t) arg;
    xQueueSendFromISR(m_gpio_evt_queue, &gpio_num, NULL);
}

void CheckForPollInInterrupts(){

    if(xQueueReceive(m_gpio_evt_queue, &m_IO_Num, portMAX_DELAY)) {

//      printf("GPIO[%d] intr, val: %d\n", m_IO_Num, gpio_get_level(m_IO_Num));
        ESP_LOGW(PERIPHERAL_IO_TAG,"GPIO[%d] intr, val: %d\n", m_IO_Num, gpio_get_level(m_IO_Num));
        switch (m_IO_Num)
        {
            case GPIO_POLL_IN:
                if (IS_POLL_IN_DETECTED() == LOW){
                    ESP_LOGW(PERIPHERAL_IO_TAG,"Interrupt in POLL IN Detected. Start Pairing...");
                    g_ExternalDevicePairingStatus |= EXT_DEVICE_SIGNAL_DETECTED;
                    SetExtDevPairingStatus(EXT_DEVICE_PAIRING_DETECTED);
                }
                break;

            case GPIO_DWN_PORT_DET:
                checkPowerDownDetection();
                break;

            default:
                ESP_LOGE(PERIPHERAL_IO_TAG,"Invalid port. %d",m_IO_Num);
                break;
        }
    }
}

void GpioInit()
{
    esp_log_level_set(PERIPHERAL_IO_TAG, ESP_LOG_INFO);

    gpio_reset_pin(GPIO_PAIR_ACK);
    gpio_reset_pin(GPIO_ESP_GREEN);
    gpio_reset_pin(GPIO_ESP_RED);

    gpio_reset_pin(GPIO_PAIRING_BTN);

    gpio_reset_pin(GPIO_nEN_RS232);
    gpio_reset_pin(GPIO_ERR_CELL_LOOP);
    gpio_reset_pin(GPIO_AUTO_TERN);

    gpio_reset_pin(GPIO_IO_INPUT1);
    gpio_reset_pin(GPIO_IO_OUTPUT1);
    gpio_reset_pin(GPIO_IO_OUTPUT2);
    gpio_reset_pin(GPIO_POLL_OUT);

    gpio_reset_pin(GPIO_DWN_PORT_DET);
    gpio_reset_pin(GPIO_EN_PWR_DWN_PORT);


    gpio_set_direction(GPIO_EN_PWR_DWN_PORT, GPIO_MODE_OUTPUT);
//    gpio_set_direction(GPIO_DWN_PORT_DET, GPIO_MODE_INPUT);

    gpio_set_direction(GPIO_PAIR_ACK, GPIO_MODE_OUTPUT);
    // See https://github.com/espressif/esp-idf/pull/1740/commits/3ef8467eaa0d54ad472452f40e4a06c566916838
    gpio_set_direction(GPIO_ESP_GREEN, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_direction(GPIO_ESP_RED, GPIO_MODE_INPUT_OUTPUT);

    gpio_set_direction(GPIO_PAIRING_BTN, GPIO_MODE_INPUT);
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

    //change gpio intrrupt type
    gpio_set_intr_type(GPIO_POLL_IN, GPIO_INTR_NEGEDGE);
    gpio_set_intr_type(GPIO_DWN_PORT_DET, GPIO_INTR_ANYEDGE);


    //create a queue to handle gpio event from isr
    m_gpio_evt_queue = xQueueCreate(10, sizeof(uint32_t));


    // Initialize the gpio ports for serial communication
    RS232_DISABLE();
    AUTO_TERN_DISABLE();
    ERR_CELL_LOOP_DISABLE();

    LED_RED_ON();
    LED_GREEN_ON();
    vTaskDelay(1000/portTICK_PERIOD_MS);
    LED_RED_OFF();
    LED_GREEN_OFF();

    checkPowerDownDetection();
}

void InstallIsrService(){
    ESP_LOGW(PERIPHERAL_IO_TAG,"InstallIsrService");
    //install gpio isr service
    gpio_install_isr_service(ESP_INTR_FLAG_DEFAULT);
    //hook isr handler for specific gpio pin
    gpio_isr_handler_add(GPIO_POLL_IN, gpio_isr_handler, (void*) GPIO_POLL_IN);
    gpio_isr_handler_add(GPIO_DWN_PORT_DET, gpio_isr_handler, (void*) GPIO_DWN_PORT_DET);


    //remove isr handler for gpio number.
    gpio_isr_handler_remove(GPIO_POLL_IN);
    gpio_isr_handler_remove(GPIO_DWN_PORT_DET);

    //hook isr handler for specific gpio pin again
    gpio_isr_handler_add(GPIO_POLL_IN, gpio_isr_handler, (void*) GPIO_POLL_IN);
    gpio_isr_handler_add(GPIO_DWN_PORT_DET, gpio_isr_handler, (void*) GPIO_DWN_PORT_DET);

    printf("Minimum free heap size: %d bytes\n", esp_get_minimum_free_heap_size());
    ESP_LOGI(PERIPHERAL_IO_TAG,"Minimum free heap size: %d bytes\n", esp_get_minimum_free_heap_size());
}



