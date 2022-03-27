/*
 * ProcessCommand.c
 *
 *  Created on: 25 Feb 2022
 *      Author: MarcLozarita
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/uart.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "mscanf.h"
#include "ProcessCommand.h"

#define CELLBUFFERTRANSMITSIZE                   30
#define HELPSIZE                                 200
#define RPDBUFFERSIZE                            150
#define COMMAND_LENGTH                           80
#define NUM_0                                    0

//#define FOR_TESTING                              0


//static QueueHandle_t uart0_queue;
static const char *PROCESS_COMMAND_TAG = "PROCESS COMMAND";

static char mCommandLine[COMMAND_LENGTH+1];
static unsigned mCommandLineIndex;
static char *mParsePointer;
static uint8_t mCommandTableIndex;
static uint8_t mBroadCastPairReqCntr;

typedef void (*TCommandHandler)(void);
typedef struct {
	char              *commandCharacter;
	TCommandHandler    handler;
	char              *help;
} TCommand;





//static TCommandHandler autoCommandHandler = NULL;

static char *boolconv(bool val){
    if (val){
        return "True";
    }else{
        return "False";
    }
}

/*
 * Function     : GetArg
 * Description  :
 * Parameters   :
 * Returns      :
 */
static bool GetArg(char **arg)
{

  ESP_EARLY_LOGD(PROCESS_COMMAND_TAG, "Get Arg", ESP_LOG_DEBUG);

  char *p;
  p = strtok(mParsePointer, " \t\r\n");

  mParsePointer = NULL;
  if (p == NULL)
    return false;

  if (arg != NULL)
    *arg = p;

  return true;
}

/*
 * Function     : SkipField
 * Description  :
 * Parameters   :
 * Returns      :
 */
void SkipField(void)
{
	GetArg(NULL);
}

/*
 * Function     : GetIntArg
 * Description  :
 * Parameters   :
 * Returns      :
 */
static bool GetIntArg(int *arg)
{
	ESP_EARLY_LOGD(PROCESS_COMMAND_TAG, "Get Int Arg",ESP_LOG_DEBUG);

	char *argString;
	if (!GetArg(&argString))
		return false;

	if (msscanf(argString,"%d",arg) != 1)
		return false;

	return true;
}

/*
 * Function     : GetHexIntArg
 * Description  :
 * Parameters   :
 * Returns      :
 */
static bool GetHexIntArg(int *arg, int *length)
{
	char *argString;
	if (!GetArg(&argString))
		return false;

	if (length != NULL)
	{
		*length = strlen(argString);
	}

	if (msscanf(argString,"%x",arg) != 1)
		return false;

	return true;
}
/*
 * Function     : GetU8ArrayArg
 * Description  :
 * Parameters   :
 * Returns      :
 */
static bool GetU8ArrayArg(uint8_t *arg, uint8_t *length)
{
	char *argString;
	char *p;
	char buf[3] = {0, 0, 0};
	int idx = 0;
	int val = 0;
	if (!GetArg(&argString))
		return false;

	p = argString;
	int argLen = strlen(argString);

	if (argLen % 2) {
		buf[0] = *p;

		if (msscanf(buf,"%x",&val) != 1)
			return false;
		p = argString + 1;
		arg[0] = (uint8_t)val;
		idx = 1;
	}

	if ((*length != 0) && (argLen > *length * 2))
		argLen = *length *2;

	argLen -= idx;
	for (int i = 0; i < argLen; i+=2){
		memcpy(buf, p+i, 2);
		if (msscanf(buf,"%x",&val) != 1)
			return false;
		arg[idx++] = (uint8_t)val;
	}

	*length = idx;

	return true;
}



/*
 * Function     : ResetParsing
 * Description  : ResetParsing
 * Parameters   :
 * Returns      :
 */
static void resetParsing(void)
{
  mParsePointer = mCommandLine;
}

static const TCommand commandTable[] = {
	{ "hlp",    CommandHelp,  "none"  },
	{ "rst",    CommandReset, "Reset" },
	{ "nfo",    CommandDeviceInfo, "Info" },
	{ "ver",    CommandVersionInfo, "Ver" },
	{ "idt",    CommandIdentifyFlash, "<id> [count]" },
	{ "upd",    CommandRequestData, "<id> <state> <shnt>" },
	{ "rpd",    CommandUpdResponse, "cellid, volt, temp, temp_ext current, resistance, shunt." },
	{ "rsp",    CommandRequestParameter, "<id> <flag> <hi> <lo> Set remote params" },
	{ "pst",    CommandStartPair,  "Start Pair" },
	{ "prq",    CommandPairingRequest, "Cell module pair request" },
	{ "prp",    CommandPairingResponse, "supply id" },
	{ "bpr",    CommandBroadCastPairReq, "broadcast pairing request" },
	{ "brp",    CommandBroadCastPairResp, "<serial id> <cell id>" },
	// Engineering commands


	{ 0,      CommandNull,  ""  } // Must be last
};

/*
 * Function     : sendBroadCastPairResp
 * Description  : Sends the brp response back to bpu controller
 * Parameters   :
 * Returns      :
 */
static bool sendBroadCastPairResp(uint8_t cellid)
{
    int outString;
    char xbuffer[HELPSIZE];

    memset(xbuffer, 0, sizeof(xbuffer)/sizeof(char));
    outString = snprintf(xbuffer, HELPSIZE,"%s %d \n\r",commandTable[mCommandTableIndex+1].commandCharacter, cellid );
    if ( !uartTransmitMessage((uint8_t *)&xbuffer, outString, OK_TRANSMIT_MSG, UART_NUM_RADIO_CHIP) )
    {
        return false;
    }
    return true;
}

static void CommandHelp(void)
{
    ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Help command"); //just a print to indicate we have entered help
    int i;
    int outString;

    for (i = 0; commandTable[i].commandCharacter != 0; i++)
    {

        outString = 0;

        char xbuffer[HELPSIZE];
        char *ptrStyle = " -> ";

        memset(xbuffer, 0, sizeof(xbuffer)/sizeof(char));
//      newSize = strlen(commandTable[i].commandCharacter) + strlen(commandTable[i].help) + strlen(ptrStyle) + 1;
        outString = snprintf(xbuffer, HELPSIZE,"%s %s %s \n\r",commandTable[i].commandCharacter, ptrStyle, commandTable[i].help );

        //TODO: Needs to distinguish from which hlp message
        uartTransmitMessage((uint8_t *)&xbuffer, outString, OK_TRANSMIT_MSG, UART_NUM_CELL_MODULES);
        uartTransmitMessage((uint8_t *)&xbuffer, outString, OK_TRANSMIT_MSG, UART_NUM_RADIO_CHIP);
    }
}


static void CommandReset(void)
{
    int param[1];

    if ( !GetIntArg(&(param[0]) ) ){
        // No parameter means reset the ESP 32 chip
        //TODO: Reset MCU
    }else{
        // TODO: Send a reset command to the corresponding cell module
        // transmitMessage(commandTable[mCommandTableIndex], size);
//        char *test = commandTable[mCommandTableIndex].commandCharacter;
    }
}

/*
 * Function     : commandDeviceInfo
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void CommandDeviceInfo(void)
{
    //printf("info");

}

static void CommandVersionInfo(void)
{
    //printf("version");
}

static void CommandIdentifyFlash(void)
{
    //printf("Identify");

}

/*
 * Function     : CommandRequestData
 * Description  : To execute the upd command received, requesting for cell data from the bpu
 * Parameters   :
 * Returns      :
 */
static void CommandRequestData(void)
{
    int param[3], outstring;
    uint16_t deviceCellId;
    char *reqData;
    char xbuffer[RPDBUFFERSIZE];
//    uint16_t deviceSerial;

    CellData_t cellData;

    // Get the control module serial number
//    deviceSerial = CtrlMngrGetControlInfo().controlSerialNumber;


    ESP_LOGI(PROCESS_COMMAND_TAG, "Sending UPD command from BPU.");

    if ( !GetIntArg(&(param[0]) ) || !GetIntArg(&(param[1])) || !GetIntArg(&(param[2])) ) {
        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "CommandRequestData parameter missing",ESP_LOG_WARN);
        return;
    }

//    if ( deviceSerial != param[0]){
//        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "CommandRequestData. Device Serial number not matched.",ESP_LOG_WARN);
//        return;
//    }

    if ( param[0] > CtrlMngrGetNumberCellsPaired() || param[0] < 0 ){

        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "CommandRequestData. Incorrect Cell-ID. Trying to request a non-existing cell id. max cell id: %d",
                CtrlMngrGetNumberCellsPaired(), ESP_LOG_WARN);
        return;
    }

    cellData = CtrlMngrGetCellData(param[0]);

    //TODO: process the param[1] and param[2]

    //Retrieve the cell data requested and send it back to the requestor.
    outstring = 0;
    char *rpdResp = commandTable[mCommandTableIndex + 1].commandCharacter;

    outstring = snprintf(xbuffer, RPDBUFFERSIZE,"%s %d %d %d %d %d %d %d %d %d %d %d \n\r",
            rpdResp, cellData.cellid, cellData.volt, cellData.ntcRes, cellData.ntcRes_B, cellData.NtcResistanceEXT,
            cellData.NtcResistanceEXT_B, cellData.current, cellData.resistance, cellData.shuntStatus, cellData.alarmStatus,
            cellData.sleepStatus );

    uartTransmitMessage((uint8_t*)xbuffer, outstring, OK_TRANSMIT_MSG, UART_NUM_RADIO_CHIP);
}

/*
 * Function     : CommandUpdResponse
 * Description  : A response by the cell module. This will contain the cell data
 *                to be stored in the control module.
 * Parameters   :
 * Returns      :
 */
static void CommandUpdResponse(void){

    ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "CommandUpdResponse",ESP_LOG_DEBUG);

    //TODO:
    const uint8_t num = 11;
    int param[num];
    CellData_t cellData;

    for (int x =0; x < num; x++){
        if ( !GetIntArg(&(param[x]) ) ){
            ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "CommandUpdResponse parameter missing",ESP_LOG_WARN);
            return;
        }

        if ( param[x] < 0 )
        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "CommandUpdResponse. Incorrect Parameter", ESP_LOG_WARN);
    }

    if ( param[0] > CtrlMngrGetNumberCellsPaired() ){
        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "CommandUpdResponse. Incorrect cell id.",ESP_LOG_WARN);
        return;
    }

    cellData.cellid             = param[0]; // id
    cellData.volt               = param[1]; // volt
    cellData.ntcRes             = param[2]; // temp
    cellData.ntcRes_B           = param[3]; // temp_b
    cellData.NtcResistanceEXT   = param[4]; // temp_ext
    cellData.NtcResistanceEXT_B = param[5]; // temp_ext_b
    cellData.current            = param[6]; // current
    cellData.resistance         = param[7]; // resistance
    cellData.shuntStatus        = param[8]; // shunt status
    cellData.alarmStatus        = param[9]; // alarm status
    cellData.sleepStatus        = param[10]; // power control/sleep status
                                             //TODO: should we include cell paired here???

    CtrlMngrSetCellData(cellData);

}

/*
 * Function     : CommandRequestParameter
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void CommandRequestParameter(void)
{
    int configtype;
    int param[2];
    int numberOfCells;
    uint16_t outstring;
    char xbuffer[RPDBUFFERSIZE];

    if ( !GetIntArg(&(configtype) ) || !GetIntArg(&(param[0])) || !GetIntArg(&(param[1]))) {
        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "Invalid parameters",ESP_LOG_WARN);
        return;
    }

    if ((configtype > BMS_CTRL_CFG_LINK_IDLE) || (configtype < CELL_CFG_BALANCE_THRESHOLD) )
    {
        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "Invalid configtype, %d",configtype ,ESP_LOG_WARN);
        return;
    }

    //TODO: Needs to clarify if we really need to store the config file to the control module?
    if ( !CtrlMngrUpdateConfigParam(configtype, param[0], param[1]) )
    {
        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "Failed to update config parameter", ESP_LOG_WARN);
        return;
    }

    numberOfCells = CtrlMngrGetNumberCellsPaired();
    char *rsp = commandTable[mCommandTableIndex].commandCharacter;

    for ( int i =0; i < numberOfCells; i++ )
    {
        outstring = snprintf(xbuffer, RPDBUFFERSIZE,"%s %d %d %d %d \n\r",rsp, i, configtype, param[0], param[1] );
        uartTransmitMessage((uint8_t*)xbuffer, outstring, OK_TRANSMIT_MSG, UART_NUM_CELL_MODULES);
    }
}

/*
 * Function     : CommandStartPair
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void CommandStartPair(void)
{
    ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Start Pairing Process",ESP_LOG_INFO);
    SetPairingStatus( PAIRING_STARTED );                // PST command received from the Radio chip.
    CtrlMngrSetNumberCellsPaired(NUM_0);               // When pairing starts, it will always resets the number of cells paired to 0.
    mBroadCastPairReqCntr = 0;
}


#ifdef FOR_TESTING
static bool OnlyForTesting(char *data, int num)
{
    char test;

    for (int cnt =0; cnt <= num; cnt++)
    {
        test = *data;
        if (uartTransmitMessage((uint8_t*)&test, 1, OK_TRANSMIT_MSG, UART_NUM_CELL_MODULES))
        {
            ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Message Sent ::::::::::::::",ESP_LOG_INFO);
            data++;
        }else{
          ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "FAILED TO SEND THE PRP command",ESP_LOG_INFO);
        }
    }

    return true;
}
#endif


/*
 * Function     : CommandPairingRequest
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void CommandPairingRequest(void)
{
    uint8_t numberOfCellPaired;
    int outstring;
    char xbuffer[CELLBUFFERTRANSMITSIZE];
    int pairState = GetPairingStatus();

    ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Pairing request received from cell module",ESP_LOG_INFO);

    if ( pairState != PAIRING_WAITING_REQUEST )
    {
        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "Pairing request not valid. Pairing state is: %d", pairState, ESP_LOG_WARN);
        return;
    }

    SetPairingStatus( PAIRING_REQUESTED );

    numberOfCellPaired = CtrlMngrGetNumberCellsPaired();

    if ( numberOfCellPaired >= CtrlMngrGetControlInfo().maximumAllowedPairedCells ){
        SetPairingStatus( PAIRING_CELLMODULES_COMPLETED );
        return;
    }

    char * prp = commandTable[mCommandTableIndex + 1].commandCharacter;
    memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);
    outstring = snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "%s %d\n\r", prp, numberOfCellPaired);

#ifdef FOR_TESTING
    if ( OnlyForTesting(xbuffer, outstring) )
    {
        ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Pairing response with cell ID: %d", numberOfCellPaired, ESP_LOG_INFO);

        numberOfCellPaired++;                               // Increment for the next cell id.
        CtrlMngrSetNumberCellsPaired(numberOfCellPaired);
        SetPairingStatus( PAIRING_WAITING_REQUEST );
    }
#else


    if ( uartTransmitMessage((uint8_t*)xbuffer, CELLBUFFERTRANSMITSIZE, OK_TRANSMIT_MSG, UART_NUM_CELL_MODULES) )                 // Send a pairing response with supply cell id to the cell module
    {
        ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Pairing response with cell ID: %d", numberOfCellPaired, ESP_LOG_INFO);

        numberOfCellPaired++;                               // Increment for the next cell id.
        CtrlMngrSetNumberCellsPaired(numberOfCellPaired);
        SetPairingStatus( PAIRING_WAITING_REQUEST );

    }
#endif
    else
    {
        // There must be something wrong, end the pairing.
        SetPairingStatus( PAIRING_DISABLE );
    }
}

static void CommandPairingResponse(void)
{

}

/*
 * Function     : CommandBroadCastPairReq
 * Description  : Broadcast pair request from the bpu
 * Parameters   :
 * Returns      :
 */
static void CommandBroadCastPairReq(void)
{
    CellData_t cellData;
    ControllerDeviceInfo_t deviceInfo;
    DefPairingStates_e pairingState;

    uint8_t totalCellsPaired;

    totalCellsPaired = CtrlMngrGetNumberCellsPaired();


    deviceInfo = CtrlMngrGetControlInfo();

    if ( (totalCellsPaired < 0) || (totalCellsPaired > deviceInfo.maximumAllowedPairedCells) )
    {
        ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "No cells paired to the controller: %d", totalCellsPaired, ESP_LOG_WARN);
        return;
    }

    pairingState = GetPairingStatus();

    // Wait for all the cell modules to be paired to this controller before sending a
    // broadcast pair response to the bpu
    if ( pairingState == PAIRING_ACCEPT_BROADCAST_REQ )
    {
        ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Pairing State: PAIRING_ACCEPT_BROADCAST_REQ");
        if ( mBroadCastPairReqCntr < totalCellsPaired)
        {
            cellData = CtrlMngrGetCellData(mBroadCastPairReqCntr);

            if ( sendBroadCastPairResp( cellData.cellid) )
            {
                cellData.cellPaired = true;
                CtrlMngrSetCellData(cellData);
            }
            mBroadCastPairReqCntr++;                  // Increment the counter every time a valid broadcast pair request is received.
        }

        if ( mBroadCastPairReqCntr == totalCellsPaired )
        {
            SetPairingStatus(PAIRING_COMPLETED);
            ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Broadcast pairing request completed");

        }
    }
    else
    {
        // Ignore the broadcast pair request.
        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "Broadcast pair request not valid. Pairing state: %d",pairingState, ESP_LOG_WARN);
        return;
    }
}

/*
 * Function     : CommandBroadCastPairResp
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void CommandBroadCastPairResp(void)
{

}

static void CommandNull(void)
{
    char *nullmsg = "{\"msg\":\"Unknown cmd\"}\n\r";
    uartTransmitMessage((uint8_t*)nullmsg, strlen(nullmsg), OK_TRANSMIT_MSG, UART_NUM_CELL_MODULES);
}






//-------------------------------------------------------------------
// Private Functions
//-------------------------------------------------------------------





/*
 * Function     : ProcessCommandLine
 * Description  : ProcessCommandLine
 * Parameters   :
 * Returns      :
 */
static void ProcessCommandLine(void)
{
  unsigned i;
  char str[4] = { 0, 0, 0, 0 };

  ESP_EARLY_LOGD(PROCESS_COMMAND_TAG, "ProcessCommandLine Function: %s", mCommandLine, ESP_LOG_DEBUG);

  for (i = 0; commandTable[i].commandCharacter != 0; i++)
  {
  	memcpy(str, mCommandLine, 3);
    //if (mCommandLine[0] == commandTable[i].commandCharacter)
  	if(strcmp(str, commandTable[i].commandCharacter) == 0)
    {
      resetParsing();
      SkipField();  // Skip over command
      mCommandTableIndex = i;
      (commandTable[i].handler)();
      return;
    }
  }
  CommandNull();
}

/*
 * Function     : CommandCharacter
 * Description  :
 * Parameters   :
 * Returns      :
 */
void CommandCharacter(uint8_t c)
{
  switch(c)
  {
  case '\n':
    break;

  case '\r':
    mCommandLine[mCommandLineIndex] = 0; // Ensure command line is terminated
    ProcessCommandLine();
    mCommandLineIndex = 0;
    break;

  case '\b':
    if (mCommandLineIndex != 0) {
      mCommandLineIndex--;
      mCommandLine[mCommandLineIndex] = 0; // Ensure command line is terminated
    }
    break;

  default:
//	ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "default cmdline: %s", mCommandLine);
    if (mCommandLineIndex < COMMAND_LENGTH) {
        mCommandLine[mCommandLineIndex++] = c;
        mCommandLine[mCommandLineIndex] = 0; // Ensure command line is terminated
    }
    break;
  }
}


/*
 * Function     : ProcessCommandInit
 * Description  :
 * Parameters   :
 * Returns      :
 */
void ProcessCommandInit(){
	esp_log_level_set(PROCESS_COMMAND_TAG, ESP_LOG_NONE);
	ESP_EARLY_LOGD(PROCESS_COMMAND_TAG, "ProcessCommandInit()", ESP_LOG_DEBUG);
	mCommandTableIndex =0;
	mCommandLineIndex = 0;
	mParsePointer = NULL;
}

void ProcessCommandGetCellUpdate()
{
    int pairState = GetPairingStatus();
    uint8_t totalCellsPaired;
    char xbuffer[CELLBUFFERTRANSMITSIZE];

    if ( pairState == PAIRING_DISABLE || pairState == PAIRING_COMPLETED  )
    {
        ESP_LOGW(PROCESS_COMMAND_TAG, "PAIRING state is: %d", pairState);
    }
    else
    {
        ESP_LOGW(PROCESS_COMMAND_TAG, "Control module is currently in pairing state. Cannot request cell update");
        return;
    }

    totalCellsPaired = CtrlMngrGetNumberCellsPaired();

    if ( totalCellsPaired == 0 )
    {
        ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "No cells paired to this control.", ESP_LOG_WARN);
        return;
    }

    char * upd = commandTable[UPD].commandCharacter;
    memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);

    for ( int cnt = 0; cnt < totalCellsPaired; cnt++ )
    {
        snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "%s %d %d %d\n\r", upd, 1, 1, cnt);
        if ( !uartTransmitMessage((uint8_t*)xbuffer, CELLBUFFERTRANSMITSIZE, OK_TRANSMIT_MSG, UART_NUM_CELL_MODULES) )
        {
            ESP_EARLY_LOGW(PROCESS_COMMAND_TAG, "Failed to send UPD command to cell id %d", cnt, ESP_LOG_WARN);
        }
    }


}







