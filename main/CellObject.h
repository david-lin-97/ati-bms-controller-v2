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
        uint16_t NtcResistanceEXT;
        bool alarmStatus;
        bool shuntStatus;
}cellData_t;

void GetData();
void SetData();


#endif /* MAIN_CELLOBJECT_H_ */
