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

#define GPIO_PAIR_ACK                            GPIO_NUM_6
#define GPIO_ESP_GREEN                           GPIO_NUM_9
#define GPIO_ESP_RED                             GPIO_NUM_10
#define GPIO_RADIO_GREEN                         GPIO_NUM_11

#define HIGH                                     1
#define LOW                                      0

#define PAIR_ACK_SIGNAL()                        do { (gpio_set_level(GPIO_PAIR_ACK, HIGH)); (vTaskDelay(100/portTICK_PERIOD_MS)); (gpio_set_level(GPIO_PAIR_ACK, LOW)); } while(0)

#define ESP_GREEN_LOW()                          gpio_set_level(GPIO_ESP_GREEN, LOW)
#define ESP_GREEN_HIGH()                         gpio_set_level(GPIO_ESP_GREEN, HIGH)
#define ESP_GREEN_TOGGLE()                       do { (gpio_set_level(GPIO_ESP_GREEN, HIGH)); (vTaskDelay(100/portTICK_PERIOD_MS)); (gpio_set_level(GPIO_ESP_GREEN, LOW)); } while (0)

#define ESP_RED_LOW()                            gpio_set_level(GPIO_ESP_RED, LOW)
#define ESP_RED_HIGH()                           gpio_set_level(GPIO_ESP_RED, HIGH)

#define RADIO_GREEN_LOW()                        gpio_set_level(GPIO_RADIO_GREEN, LOW)
#define RADIO_GREEN_HIGH()                       gpio_set_level(GPIO_RADIO_GREEN, HIGH)
#define RADIO_GREEN_TOGGLE()                     do { (gpio_set_level(GPIO_RADIO_GREEN, HIGH)); (vTaskDelay(100/portTICK_PERIOD_MS)); (gpio_set_level(GPIO_RADIO_GREEN, LOW)); } while (0)



void GpioInit();


#endif /* MAIN_PERIPHERAL_IO_H_ */
