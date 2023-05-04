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
#define MAX_CURRENT_SENSOR_MULTIPLIER       10
#define MIN_CURRENT_SENSOR_MULTIPLIER       1

#define ADC2_CHANNEL_LOW                    ADC2_CHANNEL_4
#define ADC2_CHANNEL_HIGH                   ADC2_CHANNEL_1
#define CURRENT_SENSOR_BASE_LINE            1493

void AdcCalibrationInit(void);
void AdcMeasureCurrentLow(void);
void AdcMeasureCurrentHigh(void);
int16_t AdcGetCurrentData(void);
// Should be done during the current sensor calibration....
bool AdcEvalCurrentBaseline(uint16_t *currentSensorBaseline, uint16_t *adcVoltage, uint8_t high_low);
void AdcSetCurrentSensorType(uint8_t type);


#endif /* MAIN_ADC_H_ */
