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
#define ALARM_LED_FLASHING_IDT_FREQ            5
#define ALARM_LED_FLASHING_CHECKSUMERROR_FREQ  50
// Add this define for the pairing flash frequency
#define STATUS_LED_FLASHING_PAIRING_FREQ      10  // Adjust this value to control flash rate


uint8_t g_status_led = 0;
uint32_t s_status_led_flashing_cntr =0;
uint16_t g_status_led_idt_cntr = 0 ;


uint8_t g_alarm_led = 0;
uint16_t g_alarm_led_idt_cntr = 0;
uint32_t s_alarm_led_flashing_cntr =0;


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
        case STATUS_LED_PAIRING:  
            // 50% duty cycle flashing
            if ((s_status_led_flashing_cntr % STATUS_LED_FLASHING_PAIRING_FREQ) == 0) {
                LED_STATUS_TOGGLE();
            }
            break;
        default:
            break;
    }



    if (s_status_led_flashing_cntr >= 0xFFB43480){
        s_status_led_flashing_cntr = 0;
    }
}

void alarm_led_update() {

    s_alarm_led_flashing_cntr++;

    switch(g_alarm_led) {


        case ALARM_LED_OFF:
            TURN_ALARM_LED_OFF();
            break;
        case ALARM_LED_ON:
        case ALARM_LED_CHECKSUMERROR_ON:
            TURN_ALARM_LED_ON();
            break;
        case ALARM_LED_IDT:
        case ALARM_LED_IDT_ON:
        case ALARM_LED_CHECKSUMERROR_IDT:
        case ALARM_LED_CHECKSUMERROR_IDT_ON:
            if ((s_alarm_led_flashing_cntr % ALARM_LED_FLASHING_IDT_FREQ) == 0){
                LED_ALARM_TOGGLE();
            }
            break;
        case ALARM_LED_CHECKSUMERROR:
            if ((s_alarm_led_flashing_cntr % ALARM_LED_FLASHING_CHECKSUMERROR_FREQ) == 0){
                LED_ALARM_TOGGLE();
            }
            break;
        default:
            break;
    }

    if ( (g_alarm_led & ALARM_LED_IDT) == ALARM_LED_IDT){
        if ( (s_alarm_led_flashing_cntr % ALARM_LED_FLASHING_IDT_FREQ) == 0){
            if (!g_alarm_led_idt_cntr--){
                g_alarm_led ^= ALARM_LED_IDT;
            }
        }
    }

    if (s_alarm_led_flashing_cntr >= 0xFFB43480){
            s_alarm_led_flashing_cntr = 0;
        }

}
