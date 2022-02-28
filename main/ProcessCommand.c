/*
 * ProcessCommand.c
 *
 *  Created on: 26 Jan 2022
 *      Author: rpdth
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

#include "mscanf.c"

#include "ProcessCommand.h"

//#include "main.c"

#define HELPSIZE                50
#define COMMAND_LENGTH          80
#define MSP_UART_NUM            UART_NUM_0


//static QueueHandle_t uart0_queue;
static const char *UART_INTERUPT_TAG_2 = "PROCESS COMMAND";

static char mCommandLine[COMMAND_LENGTH+1];
static unsigned mCommandLineIndex = 0;
static char *mParsePointer = NULL;

typedef void (*TCommandHandler)(void);
typedef struct {
	char              *commandCharacter;
	TCommandHandler    handler;
	char              *help;
} TCommand;

static TCommandHandler autoCommandHandler = NULL;

//static char commandLine[COMMAND_LENGTH+1];
//static unsigned commandLineIndex = 0;
static char *parsePointer = NULL;


static void ResetParsing(void)
{
	parsePointer = msp_uart_rx_string;
}


static bool GetArg(char **arg)
{

  ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "Get Arg");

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
	ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "Get Int Arg");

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

static void CommandReset(void)
{
	//printf("reset");

}

static void CommandDeviceInfo(void)
{
	//printf("info");

}

static void CommandVersionInfo(void)
{
	//printf("version");

}
static void CommandSetRole(void)
{
	//printf("Role");
	int param[3] = {0, 0, 0};

	//ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "RLE");
	GetIntArg(&(param[0]));
	GetIntArg(&(param[1]));
	GetIntArg(&(param[2]));

	ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "Params = %d %d %d", param[0], param[1], param[2]);


}

static void CommandClearAllPeers(void)
{
	//printf("Peers");

}

static void CommandListPeers(void)
{
	//printf("List Peers");

}

static void CommandRemovePeer(void)
{
	//printf("Remove Peers");

}

static void CommandIdentifyFlash(void)
{
	//printf("Identify");

}

static void CommandRequestData(void)
{
	int param[3];
	uint16_t deviceCellId;

	uint8_t test[] = "upd response"; //Only for testing

	int number_5 = 5;


	ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "CommandRequestData");
//	char *x;
//
//
//
//	sprintf(x, "%d", number_5);
	uart_write_bytes(UART_NUM_1, test, 12);
//	uart_write_bytes(MSP_UART_NUM,(uint8_t *) x, 1);

	vTaskDelay( 100 / portTICK_PERIOD_MS );


}

static void CommandRequestParameter(void)
{

}

static void CommandStartPair(void)
{
	//uart_write_bytes(MSP_UART_NUM, (uint8_t *) "test", 4);
	char test[] = "test";
//	uart_write_bytes(MSP_UART_NUM,(uint8_t *) test, 4);

}

static void CommandNull(void)
{
	//printf("\"msg\":\"Unkn cmd\"");
}

static void CommandHelp(void);


static const TCommand commandTable[] = {
	{ "hlp",    CommandHelp,  "none"  },
	//{ "bsl",    CommandBootloader, "Bootloader Mode" },
	{ "rst",    CommandReset, "Reset" },
	{ "nfo",    CommandDeviceInfo, "Info" },
	{ "ver",    CommandVersionInfo, "Ver" },
	{ "rle",    CommandSetRole, "[rle] Get/Set role" },

	{ "lsd",    CommandListPeers, "List peers" },
	{ "rmd",    CommandRemovePeer, "<id> Remove peer" },
	{ "cld",    CommandClearAllPeers, "Clear peers" },


	{ "idt",    CommandIdentifyFlash, "<id> [count]" },
	{ "upd",    CommandRequestData, "<id> <state> <shnt>" },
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

static void CommandHelp(void)
{
	ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "Help command"); //just a print to indicate we have entered help
    int i;
    int newSize, outString;

	for (i = 0; commandTable[i].commandCharacter != 0; i++)
	{
		newSize = 0;
		outString = 0;

		char xbuffer[HELPSIZE];
		char *ptrStyle = " -> ";

		memset(xbuffer, 0, sizeof(xbuffer)/sizeof(char));
		newSize = strlen(commandTable[i].commandCharacter) + strlen(commandTable[i].help) + strlen(ptrStyle) + 1;
		outString = snprintf(xbuffer, newSize,"%s%s%s \n",commandTable[i].commandCharacter, ptrStyle, commandTable[i].help );
		ESP_EARLY_LOGI( UART_INTERUPT_TAG_2, "returned number of characters: %d",outString );
		uart_write_bytes( UART_NUM_1, (uint8_t *)&xbuffer, outString );
		vTaskDelay(10 / portTICK_PERIOD_MS);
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


/*
 * Function     : ResetParsing
 * Description  : ResetParsing
 * Parameters   :
 * Returns      :
 */
static void ProcessCommandLine(void)
{
  unsigned i;
  char str[4] = { 0, 0, 0, 0 };

  ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "ProcessCommandLine Function: %s", mCommandLine);

  for (i = 0; commandTable[i].commandCharacter != 0; i++)
  {
  	memcpy(str, mCommandLine, 3);
    //if (mCommandLine[0] == commandTable[i].commandCharacter)
  	if(strcmp(str, commandTable[i].commandCharacter) == 0)
    {
      resetParsing();
      SkipField();  // Skip over command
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
	ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "case 1 newLine cmdline");
    break;

  case '\r':
	ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "case 2 newLine cmdline");
    mCommandLine[mCommandLineIndex] = 0; // Ensure command line is terminated
    ProcessCommandLine();
    mCommandLineIndex = 0;
    break;

  case '\b':
	ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "case 3 newLine cmdline");
    if (mCommandLineIndex != 0) {
      mCommandLineIndex--;
      mCommandLine[mCommandLineIndex] = 0; // Ensure command line is terminated
    }
    break;

  default:
	ESP_EARLY_LOGI(UART_INTERUPT_TAG_2, "default cmdline: %s", mCommandLine);
    if (mCommandLineIndex < COMMAND_LENGTH) {
        mCommandLine[mCommandLineIndex++] = c;
        mCommandLine[mCommandLineIndex] = 0; // Ensure command line is terminated
    }
    break;
  }
}

void ProcessCommandInit(){
	esp_log_level_set(UART_INTERUPT_TAG_2, ESP_LOG_INFO);
}








