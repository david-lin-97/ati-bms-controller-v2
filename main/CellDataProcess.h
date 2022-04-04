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
    GETCELLDATA_RECEIVED

}DefGetCellDataStates_e;


void CellDataProcessInit();
void CellDataProcessLoop();

void SetCellDataProcessStatus(DefGetCellDataStates_e state);


#endif /* MAIN_CELLDATAPROCESS_H_ */
