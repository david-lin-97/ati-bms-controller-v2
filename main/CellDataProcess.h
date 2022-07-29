/*
 * GetCellDataProcessLoop.h
 *
 *  Created on: 31 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_CELLDATAPROCESS_H_
#define MAIN_CELLDATAPROCESS_H_

#include "ProcessCommand.h"

typedef enum
{
    GETCELLDATA_SUSPENDED=0,
    GETCELLDATA_UPD,
    GETCELLDATA_WAITING_REQUEST,
    GETCELLDATA_RECEIVED,
    GETCELLDATA_ANALYSED_ALL

}DefGetCellDataStates_e;


void CellDataProcessInit();
void CellDataProcessLoop();

void SetCellDataProcessStatus(DefGetCellDataStates_e state);
DefGetCellDataStates_e GetCellDataProcessStatus();
void SetOneCellModuleToSleep(bool value);


#endif /* MAIN_CELLDATAPROCESS_H_ */
