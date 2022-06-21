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

void AdcCalibrationInit(void);
void AdcMeasureCurrent(void);
uint16_t AdcGetCurrentData(void);


#endif /* MAIN_ADC_H_ */
