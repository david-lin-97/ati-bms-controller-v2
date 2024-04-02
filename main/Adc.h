/*
 * Adc.h
 *
 *  Created on: 20 June 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_ADC_H_
#define MAIN_ADC_H_

#include <stdio.h>
#include <stdlib.h>
#include "esp_adc_cal.h"

#define CURRENT_TYPE_25_AMP                 25
#define CURRENT_TYPE_50_AMP                 50
#define CURRENT_TYPE_100_AMP                100
#define CURRENT_TYPE_200_AMP                200
#define CURRENT_TYPE_400_AMP                400
#define CURRENT_TYPE_600_AMP                600
#define CURRENT_TYPE_800_AMP                800
#define CURRENT_TYPE_1000_AMP                1000
#define MAX_CURRENT_SENSOR_MULTIPLIER       10
#define MIN_CURRENT_SENSOR_MULTIPLIER       1

#define ADC2_CHANNEL_LOW                    ADC2_CHANNEL_4
#define ADC2_CHANNEL_HIGH                   ADC2_CHANNEL_1
#define CURRENT_SENSOR_BASE_LINE            1493

void adc_init(void);
void adc_measure_current_low(void);
void adc_measure_current_high(void);
int16_t adc_get_current(void);
// Should be done during the current sensor calibration....
bool adc_calibrate_baseline(uint16_t *currentSensorBaseline, uint16_t *adcVoltage, uint8_t high_low);


#endif /* MAIN_ADC_H_ */
