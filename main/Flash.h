/*
 * Flash.h
 *
 *  Created on: 11 Mar 2022
 *      Author: Marc.Lozarita
 */

#ifndef MAIN_FLASH_H_
#define MAIN_FLASH_H_


void FlashInit(void);
bool FlashWrite(char* key, int32_t value);
bool FlashRead(char* key, int32_t *value);


#endif /* MAIN_FLASH_H_ */
