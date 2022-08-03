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


#define GPIO_nEN_RS485                           GPIO_NUM_0
#define GPIO_PAIR_ACK                            GPIO_NUM_4
#define GPIO_nEN_RS232                           GPIO_NUM_5
#define GPIO_ERR_CELL_LOOP                       GPIO_NUM_7
#define GPIO_IO_OUTPUT2                          GPIO_NUM_18
#define GPIO_IO_OUTPUT1                          GPIO_NUM_21
#define GPIO_IO_INPUT1                           GPIO_NUM_35
#define GPIO_AUTO_TERN                           GPIO_NUM_36
#define GPIO_ESP_GREEN                           GPIO_NUM_46
#define GPIO_ESP_RED                             GPIO_NUM_45


#define HIGH                                     1
#define LOW                                      0

#define PAIR_ACK_SIGNAL()                        do { (gpio_set_level(GPIO_PAIR_ACK, LOW)); (vTaskDelay(1000/portTICK_PERIOD_MS)); (gpio_set_level(GPIO_PAIR_ACK, HIGH)); } while(0)
#define PAIR_ACK_LOW()                           gpio_set_level(GPIO_PAIR_ACK, LOW);
#define PAIR_ACK_HIGH()                          gpio_set_level(GPIO_PAIR_ACK, HIGH);

#define ESP_GREEN_ON()                           gpio_set_level(GPIO_ESP_GREEN, LOW)
#define ESP_GREEN_OFF()                          gpio_set_level(GPIO_ESP_GREEN, HIGH)
#define ESP_GREEN_TOGGLE()                       do { (gpio_set_level(GPIO_ESP_GREEN, HIGH)); (vTaskDelay(1000/portTICK_PERIOD_MS)); (gpio_set_level(GPIO_ESP_GREEN, LOW)); } while (0)

#define ESP_RED_ON()                             gpio_set_level(GPIO_ESP_RED, LOW)
#define ESP_RED_OFF()                            gpio_set_level(GPIO_ESP_RED, HIGH)
#define ESP_RED_TOGGLE()                         do { (gpio_set_level(GPIO_ESP_RED, HIGH)); (vTaskDelay(2000/portTICK_PERIOD_MS)); (gpio_set_level(GPIO_ESP_RED, LOW)); } while (0)
#define IS_ESP_RED_ON_ENABLE()                   gpio_get_level(GPIO_ESP_RED)

#define RS485_ENABLE()                           gpio_set_level(GPIO_nEN_RS485, LOW)
#define RS485_DISABLE()                          gpio_set_level(GPIO_nEN_RS485, HIGH)
#define IS_RS485_ENABLE()                        gpio_get_level(GPIO_nEN_RS485)

#define RS232_ENABLE()                           gpio_set_level(GPIO_nEN_RS232, LOW)
#define RS232_DISABLE()                          gpio_set_level(GPIO_nEN_RS232, HIGH)
#define IS_RS232_ENABLE()                        gpio_get_level(GPIO_nEN_RS232)

#define AUTO_TERN_ENABLE()                       gpio_set_level(GPIO_AUTO_TERN, LOW)
#define AUTO_TERN_DISABLE()                      gpio_set_level(GPIO_AUTO_TERN, HIGH)

#define ERR_CELL_LOOP_ENABLE()                   gpio_set_level(GPIO_ERR_CELL_LOOP, HIGH)
#define ERR_CELL_LOOP_DISABLE()                  gpio_set_level(GPIO_ERR_CELL_LOOP, LOW)
#define IS_ERR_CELL_LOOP_ENABLE()                gpio_get_level(GPIO_ERR_CELL_LOOP)


void GpioInit();


#endif /* MAIN_PERIPHERAL_IO_H_ */
