/*
 * LedStatusUpdate.c
 *
 *  Created on: 22 Mar 2023
 *      Author: Marc.Lozarita
 */

#include <stdio.h>
#include <stdlib.h>
#include "Peripheral_IO.h"
#include "LedStatusUpdate.h"

#define STATUS_LED_FLASHING_WIFI_FREQ          50
#define STATUS_LED_FLASHING_IDT_FREQ           5


uint8_t g_status_led = 0;
uint32_t s_status_led_flashing_cntr =0;
uint16_t g_status_led_idt_cntr = 0 ;

void status_led_update()
{
    s_status_led_flashing_cntr++;

    switch (g_status_led){

        case STATUS_LED_ON :
            TURN_STATUS_LED_ON();
            break;
        case STATUS_LED_WIFI:
            if ((s_status_led_flashing_cntr % STATUS_LED_FLASHING_WIFI_FREQ) == 0){
                LED_STATUS_TOGGLE();
            }
            break;

        case STATUS_LED_IDT:
        case STATUS_LED_IDT_WIFI:
            if ((s_status_led_flashing_cntr % STATUS_LED_FLASHING_IDT_FREQ) == 0){
                LED_STATUS_TOGGLE();
            }
            break;
        default:
            break;
    }

    if ( (g_status_led & STATUS_LED_IDT) == STATUS_LED_IDT){
        if ( (s_status_led_flashing_cntr % STATUS_LED_FLASHING_IDT_FREQ) == 0){
            if (!g_status_led_idt_cntr--){
                g_status_led ^= STATUS_LED_IDT;
            }
        }
    }

    if (s_status_led_flashing_cntr >= 0xFFB43480){
        s_status_led_flashing_cntr = 0;
    }
}
