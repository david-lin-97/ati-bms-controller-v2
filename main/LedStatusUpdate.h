/*
 * LedStatusUpdate.h
 *
 *  Created on: 22 Mar 2023
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_LEDSTATUSUPDATE_H_
#define MAIN_LEDSTATUSUPDATE_H_

#define STATUS_LED_ON                                      0x00
#define STATUS_LED_WIFI                                    0x01
#define STATUS_LED_IDT                                     0x02
#define STATUS_LED_IDT_WIFI                                0x03

void status_led_update();



#endif /* MAIN_LEDSTATUSUPDATE_H_ */
