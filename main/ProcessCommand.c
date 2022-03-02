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

//#include "main.c"

#define HELPSIZE                                 200
#define RPDBUFFERSIZE                            150
#define COMMAND_LENGTH                           80
#define MSP_UART_NUM                             UART_NUM_0


//static QueueHandle_t uart0_queue;
static const char *PROCESS_COMMAND_TAG = "PROCESS COMMAND";

static char mCommandLine[COMMAND_LENGTH+1];
static unsigned mCommandLineIndex;
static char *mParsePointer;
static uint8_t mCommandTableIndex;

typedef void (*TCommandHandler)(void);
typedef struct {
	char              *commandCharacter;
	TCommandHandler    handler;
	char              *help;
} TCommand;

static TCommandHandler autoCommandHandler = NULL;

static char *boolconv(bool val){
    if (val){
        return "True";
    }else{
        return "False";
    }
}

static void transmitMessage(uint8_t *msg, int size){

    ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Transmit message size: %d", size, ESP_LOG_DEBUG);

	uart_write_bytes(UART_NUM_1, msg, size);
	vTaskDelay( 100 / portTICK_PERIOD_MS );        // IMPORTANT: Adjusting this task delay might cause some stack overflow error.
	                                               // if need to modify, retest the other functions that calls this method.
}

static bool GetArg(char **arg)
{

  ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Get Arg");

  char *p;
  p = strtok(mParsePointer, " \t\r\n");

  mParsePointer = NULL;
  if (p == NULL)
    return false;

  if (arg != NULL)
    *arg = p;

  return true;
}

void SkipField(void)
{
	GetArg(NULL);
}

static bool GetIntArg(int *arg)
{
	ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Get Int Arg");

	char *argString;
	if (!GetArg(&argString))
		return false;

	if (msscanf(argString,"%d",arg) != 1)
		return false;

	return true;
}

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
            ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "CommandUpdResponse parameter missing",ESP_LOG_WARN);
            return;
        }

        if ( param[x] < 0 )
        ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "CommandUpdResponse. Incorrect Parameter", ESP_LOG_WARN);
    }

    if ( param[0] > CtrlMngrGetControlInfo().numberOfPairedCells ){
        ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "CommandUpdResponse. Incorrect cell id.",ESP_LOG_WARN);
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

    CtrlMngrSetCellData(cellData);

}

static void CommandRequestParameter(void)
{

}

static void CommandStartPair(void)
{

	char test[] = "test";
//	uart_write_bytes(MSP_UART_NUM,(uint8_t *) test, 4);

}

static void CommandNull(void)
{
	char *nullmsg = "{\"msg\":\"Unknown cmd\"}\n\r";
	transmitMessage((uint8_t*)nullmsg, strlen(nullmsg));
}





static const TCommand commandTable[] = {
	{ "hlp",    CommandHelp,  "none"  },
	//{ "bsl",    CommandBootloader, "Bootloader Mode" },
	{ "rst",    CommandReset, "Reset" },
	{ "nfo",    CommandDeviceInfo, "Info" },
	{ "ver",    CommandVersionInfo, "Ver" },
//	{ "lsd",    CommandListPeers, "List peers" },
//	{ "rmd",    CommandRemovePeer, "<id> Remove peer" },
//	{ "cld",    CommandClearAllPeers, "Clear peers" },
	{ "idt",    CommandIdentifyFlash, "<id> [count]" },
	{ "upd",    CommandRequestData, "<id> <state> <shnt>" },
	{ "rpd",    CommandUpdResponse, "Status, id, volt, temp, temp_ext current, resistance, shunt." },
	//{ "rsw",    CommandRadioRemoteSwitch, "<id> <hex> Set remote switch" },
	{ "rsp",    CommandRequestParameter, "<id> <flag> <hi> <lo> Set remote params" },
	//{ "txc",    CommandRadioSendCfgAddress, "<id> <c> <p> <f> <To > <top> <tof> Send CfgAddress command to node" },

//    { "led",    CommandLedControl, "<LED> <state> set LED state" },
//    { "pin",    CommandPinControl, "<pin> <state> set pin state" },
	{ "pst",    CommandStartPair,  "Pair" },

	//{ "pir",    CommandTestPair,  "test pair packet" },
	//{ "cch",    CommandRadioSendChangeChannel,  "change remote channel" },

	{ 0,      CommandNull,  ""  } // Must be last
};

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
    uint16_t deviceSerial;

    CellData_t cellData;

    // Get the control module serial number
    deviceSerial = CtrlMngrGetControlInfo().controlSerialNumber;


    ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "CommandRequestData. Device Serial Number: %d", deviceSerial);

    if ( !GetIntArg(&(param[0]) ) || !GetIntArg(&(param[1])) || !GetIntArg(&(param[2]))) {
        ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "CommandRequestData parameter missing",ESP_LOG_WARN);
        return;
    }

    if ( deviceSerial != param[0]){
        ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "CommandRequestData. Device Serial number not matched.",ESP_LOG_WARN);
        return;
    }

    if ( param[2] >= CtrlMngrGetControlInfo().numberOfPairedCells || param[2] < 0 ){

        ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "CommandRequestData. Incorrect Cell-ID. Trying to request a non-existing cell id. max cell id: %d",
                       CtrlMngrGetControlInfo().numberOfPairedCells, ESP_LOG_WARN);
        return;
    }

    cellData = CtrlMngrGetCellData(param[2]);

    //Retrieve the cell data requested and send it back to the requestor.
    outstring = 0;
    char *rpdResp = commandTable[mCommandTableIndex + 1].commandCharacter;

    outstring = snprintf(xbuffer, RPDBUFFERSIZE,"%s %d-%d, %d, %d, %d, %d, %d, %d, %d, %s, %s \n\r",
            rpdResp, deviceSerial, cellData.cellid, cellData.volt, cellData.ntcRes, cellData.ntcRes_B, cellData.NtcResistanceEXT,
            cellData.NtcResistanceEXT_B, cellData.current, cellData.resistance, (char*)boolconv(cellData.shuntStatus), (char*)boolconv(cellData.alarmStatus));               //TODO: Remove the magic number

    transmitMessage((uint8_t*)xbuffer, outstring);
}

static void CommandHelp(void)
{
	ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "Help command"); //just a print to indicate we have entered help
    int i;
    int newSize, outString;

	for (i = 0; commandTable[i].commandCharacter != 0; i++)
	{
		newSize = 0;
		outString = 0;

		char xbuffer[HELPSIZE];
		char *ptrStyle = " -> ";

		memset(xbuffer, 0, sizeof(xbuffer)/sizeof(char));
//		newSize = strlen(commandTable[i].commandCharacter) + strlen(commandTable[i].help) + strlen(ptrStyle) + 1;
		outString = snprintf(xbuffer, HELPSIZE,"%s %s %s \n\r",commandTable[i].commandCharacter, ptrStyle, commandTable[i].help );

		transmitMessage((uint8_t *)&xbuffer, outString);
	}
}

//-------------------------------------------------------------------
// Private Functions
//-------------------------------------------------------------------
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

static void CommandReset(void)
{
	int param[1];

	if ( !GetIntArg(&(param[0]) ) ){
		// No parameter means reset the ESP 32 chip
		//TODO: Reset MCU
	}else{
		// TODO: Send a reset command to the corresponding cell module
		// transmitMessage(commandTable[mCommandTableIndex], size);
		char *test = commandTable[mCommandTableIndex].commandCharacter;
	}
}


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

  ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "ProcessCommandLine Function: %s", mCommandLine);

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
	ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "default cmdline: %s", mCommandLine);
    if (mCommandLineIndex < COMMAND_LENGTH) {
        mCommandLine[mCommandLineIndex++] = c;
        mCommandLine[mCommandLineIndex] = 0; // Ensure command line is terminated
    }
    break;
  }
}

void ProcessCommandInit(){
	esp_log_level_set(PROCESS_COMMAND_TAG, ESP_LOG_INFO);
	ESP_EARLY_LOGI(PROCESS_COMMAND_TAG, "ProcessCommandInit()");
	mCommandTableIndex =0;
	mCommandLineIndex = 0;
	mParsePointer = NULL;
}








