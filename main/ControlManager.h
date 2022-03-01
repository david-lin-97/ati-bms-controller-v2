/*
 * ControlManager.h
 *
 *  Created on: 2 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_CONTROLMANAGER_H_
#define MAIN_CONTROLMANAGER_H_

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/uart.h"
#include "esp_log.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "CellObject.h"

typedef struct{
        uint8_t  numberOfPairedCells;
        uint16_t controlSerialNumber;
}ControllerDeviceInfo_t;


void CtrlMngrInit();
cellData_t CtrlMngrGetCellData(uint8_t cellid);
bool CtrlMngrSetCellData(int cellid, cellData_t data);
void CtrlMngrCreateObjects(uint8_t num);

ControllerDeviceInfo_t CtrlMngrGetControlInfo();
void CtrlMngrSetControlInfo(ControllerDeviceInfo_t info);



#endif /* MAIN_CONTROLMANAGER_H_ */
