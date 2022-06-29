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

//    gpio_reset_pin(GPIO_ESP_GREEN);
//    gpio_reset_pin(GPIO_ESP_RED);
//    gpio_reset_pin(GPIO_RADIO_GREEN);


//    gpio_config_t gpioH = {0};
//    gpioH.mode = GPIO_MODE_OUTPUT;
//    gpioH.pull_down_en = GPIO_PULLDOWN_ENABLE;
//
//    gpio_config(&gpioH);
    gpio_set_direction(GPIO_PAIR_ACK, GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_ESP_GREEN, GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_ESP_RED, GPIO_MODE_OUTPUT);

    // Set the pair ack pin to low
    gpio_set_level(GPIO_PAIR_ACK, HIGH);

//    //Turning ON both the LEDs
//    gpio_set_level(GPIO_ESP_GREEN, LOW);
//    gpio_set_level(GPIO_ESP_RED, LOW);
//    vTaskDelay(1000/portTICK_PERIOD_MS);
//    //Turning OFF both the LEDs
//    gpio_set_level(GPIO_ESP_GREEN, HIGH);
//    gpio_set_level(GPIO_ESP_RED, HIGH);

    ESP_RED_ON();
    ESP_GREEN_ON();
    vTaskDelay(1000/portTICK_PERIOD_MS);
    ESP_RED_OFF();
    ESP_GREEN_OFF();


}
