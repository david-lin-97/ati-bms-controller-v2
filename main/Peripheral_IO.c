/*
 * Peripherals.c
 *
 *  Created on: 14 Mar 2022
 *      Author: Marc.Lozarita
 */

#include "Peripheral_IO.h"

void GpioInit()
{

    gpio_reset_pin(GPIO_PAIR_ACK);
    gpio_reset_pin(GPIO_ESP_GREEN);
    gpio_reset_pin(GPIO_ESP_RED);

    gpio_reset_pin(GPIO_nEN_RS485);
    gpio_reset_pin(GPIO_nEN_RS232);
    gpio_reset_pin(GPIO_ERR_CELL_LOOP);
    gpio_reset_pin(GPIO_AUTO_TERN);

    gpio_reset_pin(GPIO_IO_INPUT1);
    gpio_reset_pin(GPIO_IO_OUTPUT1);
    gpio_reset_pin(GPIO_IO_OUTPUT2);


    gpio_set_direction(GPIO_PAIR_ACK, GPIO_MODE_OUTPUT);
    // See https://github.com/espressif/esp-idf/pull/1740/commits/3ef8467eaa0d54ad472452f40e4a06c566916838
    gpio_set_direction(GPIO_ESP_GREEN, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_direction(GPIO_ESP_RED, GPIO_MODE_INPUT_OUTPUT);

    gpio_set_direction(GPIO_nEN_RS485, GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_nEN_RS232, GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_AUTO_TERN, GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_IO_OUTPUT1, GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_IO_OUTPUT2, GPIO_MODE_OUTPUT);

    gpio_set_direction(GPIO_ERR_CELL_LOOP, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_direction(GPIO_IO_INPUT1, GPIO_MODE_INPUT);

    // Set the pair ack pin to low
    gpio_set_level(GPIO_PAIR_ACK, HIGH);

    // Initialize the gpio ports for serial communication
    RS485_DISABLE();
    RS232_DISABLE();
    AUTO_TERN_DISABLE();
    ERR_CELL_LOOP_DISABLE();

    LED_RED_ON();
    LED_GREEN_ON();
    vTaskDelay(1000/portTICK_PERIOD_MS);
    LED_RED_OFF();
    LED_GREEN_OFF();

}

