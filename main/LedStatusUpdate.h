/*
 * LedStatusUpdate.h
 *
 *  Created on: 22 Mar 2023
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_LEDSTATUSUPDATE_H_
#define MAIN_LEDSTATUSUPDATE_H_

#define STATUS_LED_ON                    0x00
#define STATUS_LED_WIFI                  0x01
#define STATUS_LED_PAIRING               0x02

#define ALARM_LED_OFF                    0x00
#define ALARM_LED_ON                     0x01
#define ALARM_LED_IDT                    0x02
#define ALARM_LED_IDT_ON                 0x03
#define ALARM_LED_CHECKSUMERROR          0x04
#define ALARM_LED_CHECKSUMERROR_ON       0x05
#define ALARM_LED_CHECKSUMERROR_IDT      0x06
#define ALARM_LED_CHECKSUMERROR_IDT_ON   0x07


void status_led_update();
void alarm_led_update();

// Add extern declaration for g_status_led
extern uint8_t g_status_led;

#endif /* MAIN_LEDSTATUSUPDATE_H_ */
