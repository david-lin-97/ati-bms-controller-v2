/*
 * CellObject.h
 *
 *  Created on: 2 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_CELLOBJECT_H_
#define MAIN_CELLOBJECT_H_

#include <stdio.h>
#include <stdbool.h>

typedef struct{
        uint8_t cellid;
        uint16_t volt;
        uint16_t resistance;
        uint16_t ntcRes;
        uint16_t ntcRes_B;
        uint16_t NtcResistanceEXT;
        uint16_t NtcResistanceEXT_B;
        uint16_t current;                        // NOTE: This will only have a value for first cell id, otherwise current value is 0.
        bool alarmStatus;
        bool shuntStatus;
        bool sleepStatus;
}CellData_t;

void GetData();
void SetData();


#endif /* MAIN_CELLOBJECT_H_ */
