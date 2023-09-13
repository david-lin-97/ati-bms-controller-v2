/*
 * Peripherals.h
 *
 *  Created on: 14 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_PERIPHERAL_IO_H_
#define MAIN_PERIPHERAL_IO_H_

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "freertos/queue.h"

#define GPIO_PAIRING_HARD_RST_BTN                GPIO_NUM_0   // This button has 3 functions. Pairing button and resetting wifi to access point and setting NVM data to default.
#define GPIO_PAIRING_HARD_RST_BTN_SEL            (1ULL<<GPIO_NUM_0)
#define GPIO_PAIR_ACK                            GPIO_NUM_4
#define GPIO_nEN_RS232                           GPIO_NUM_5
#define GPIO_ERR_CELL_LOOP                       GPIO_NUM_7
#define GPIO_EN_PWR_DWN_PORT                     GPIO_NUM_16
#define GPIO_DWN_PORT_DET                        GPIO_NUM_17
#define GPIO_DWN_PORT_SEL                        (1ULL<<GPIO_NUM_17)
#define GPIO_IO_OUTPUT2                          GPIO_NUM_18
#define GPIO_IO_OUTPUT1                          GPIO_NUM_21
#define GPIO_IO_INPUT1                           GPIO_NUM_35
#define GPIO_AUTO_TERN                           GPIO_NUM_36
#define GPIO_POLL_OUT                            GPIO_NUM_37
#define GPIO_POLL_IN                             GPIO_NUM_38
#define GPIO_POLL_IN_SEL                         (1ULL<<GPIO_NUM_38)
#define GPIO_ESP_GREEN                           GPIO_NUM_46
#define GPIO_ESP_RED                             GPIO_NUM_45



#define HIGH                                     1
#define LOW                                      0

#define PAIR_ACK_SIGNAL()                        do { (gpio_set_level(GPIO_PAIR_ACK, LOW)); (vTaskDelay(1000/portTICK_PERIOD_MS)); (gpio_set_level(GPIO_PAIR_ACK, HIGH)); } while(0)

#define LED_STATUS_ON()                          gpio_set_level(GPIO_ESP_GREEN, LOW)
#define LED_STATUS_OFF()                         gpio_set_level(GPIO_ESP_GREEN, HIGH)
#define IS_STATUS_LED_OFF()                      gpio_get_level(GPIO_ESP_GREEN)
#define TURN_STATUS_LED_ON()                     do { if (IS_STATUS_LED_OFF()) {LED_STATUS_ON();} } while (0)
#define TURN_STATUS_LED_OFF()                    do { if (!IS_STATUS_LED_OFF()) {LED_STATUS_OFF();} } while (0)

#define LED_STATUS_TOGGLE()                      do { if (IS_STATUS_LED_OFF()) {LED_STATUS_ON();}else{LED_STATUS_OFF();} } while (0)

#define LED_ALARM_ON()                           ESP_ERROR_CHECK(gpio_set_level(GPIO_ESP_RED, LOW))
#define LED_ALARM_OFF()                          ESP_ERROR_CHECK(gpio_set_level(GPIO_ESP_RED, HIGH))
#define IS_LED_ALARM_OFF()                       gpio_get_level(GPIO_ESP_RED) // RETURNS HIGH if DISABLE
#define TURN_ALARM_LED_ON()                      do { if (IS_LED_ALARM_OFF()) {LED_ALARM_ON();} } while (0)
#define TURN_ALARM_LED_OFF()                     do { if (!IS_LED_ALARM_OFF()) {LED_ALARM_OFF();} } while (0)

//#define LED_ALARM_TOGGLE()                       do { (gpio_set_level(GPIO_ESP_RED, HIGH)); (vTaskDelay(2000/portTICK_PERIOD_MS)); (gpio_set_level(GPIO_ESP_RED, LOW)); } while (0)
#define LED_ALARM_TOGGLE()                      do { if (IS_LED_ALARM_OFF()) {LED_ALARM_ON();}else{LED_ALARM_OFF();} } while (0)

#define RS232_ENABLE()                           gpio_set_level(GPIO_nEN_RS232, LOW)
#define RS232_DISABLE()                          gpio_set_level(GPIO_nEN_RS232, HIGH)
#define IS_RS232_DISABLE()                       gpio_get_level(GPIO_nEN_RS232) // RETURNs HIGH if DISABLE

#define AUTO_TERN_ENABLE()                       gpio_set_level(GPIO_AUTO_TERN, HIGH)
#define AUTO_TERN_DISABLE()                      gpio_set_level(GPIO_AUTO_TERN, LOW)
#define IS_AUTO_TERN_ENABLE()                    gpio_get_level(GPIO_AUTO_TERN)

#define ERR_CELL_LOOP_ENABLE()                   gpio_set_level(GPIO_ERR_CELL_LOOP, HIGH)
#define ERR_CELL_LOOP_DISABLE()                  gpio_set_level(GPIO_ERR_CELL_LOOP, LOW)
#define IS_ERR_CELL_LOOP_ENABLE()                gpio_get_level(GPIO_ERR_CELL_LOOP) // RETURNS HIGH if ENABLE

#define POLL_OUT_SIGNAL()                        do { (gpio_set_level(GPIO_POLL_OUT, LOW)); (vTaskDelay(1000/portTICK_PERIOD_MS)); (gpio_set_level(GPIO_POLL_OUT, HIGH)); } while(0)

#define PWR_DWN_PORT_ENABLE()                    gpio_set_level(GPIO_EN_PWR_DWN_PORT, HIGH)
#define PWR_DWN_PORT_DISABLE()                   gpio_set_level(GPIO_EN_PWR_DWN_PORT, LOW)
#define IS_PWR_DWN_PORT_ENABLE()                 gpio_get_level(GPIO_EN_PWR_DWN_PORT)

#define IS_DOWN_PORT_DETECTED()                  gpio_get_level(GPIO_DWN_PORT_DET)
#define IS_POLL_IN_DETECTED()                    gpio_get_level(GPIO_POLL_IN)


void GpioInit();
void InstallIsrService();
void CheckForGpioInterrupts();
void button_pressed_time_out_callback(void *arg);


#endif /* MAIN_PERIPHERAL_IO_H_ */
