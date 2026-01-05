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
//#include <stdio.h>
#include <inttypes.h>
//#include <esp_wifi.h>
#include <cJSON.h>
#include <CommonStrings.h>
#include "esp_ota_ops.h"
#include "mscanf.h"
#include "ProcessCommand.h"
#include "Http.h"
#include "Adc.h"
#include "Flash.h"
#include "ExternalPairingProcess.h"
#include "LedStatusUpdate.h"
#include "esp_timer.h"
#include "inttypes.h"

#define NTC_B_CONSTANT                           3380
#define CELLID_ZERO                              0
#define HELPSIZE                                 200
#define RPDBUFFERSIZE                            150
#define COMMAND_LENGTH                           80
#define RSP_DELAY                                500
#define CAL_DELAY                                500
#define EXTERNAL_CMD_TIMEOUT                     (300*MICROSECOND)


//static QueueHandle_t uart0_queue;
static const char *PROCESS_COMMAND_TAG = "PROC CMD";

static char mCommandLine[COMMAND_LENGTH+1];
static unsigned mCommandLineIndex;
static char mCommandLineCell[COMMAND_LENGTH+1];
static unsigned mCommandLineCellIndex;
static int mCommandLineArguments;
static char *mParsePointer;
uint8_t g_ConfigurationFlag;
static char* s_command_result_buffer;

bool g_HwConfigChangeFromPrevious;
esp_timer_handle_t s_external_device_command_time_out_hanlder=NULL;

extern uint8_t g_celldata_id_Cntr;
extern uint16_t g_alarm_led_idt_cntr;
extern uint8_t g_alarm_led;
char *g_http_command_result;
char *g_radio_firmware;

////////////////////////////////////
static unsigned int LowCellVoltcount;
static unsigned int HiCellVoltcount;
extern uint8_t g_cell_timeout_Cntr;
///////////////////////////////////

/**
 * ESP32 timer configuration passed to esp_timer_create.
 */
const esp_timer_create_args_t external_device_command_time_out_args = {
        .callback = &external_device_command_time_out_callback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "cmdTimeOut"
};

static void CommandHelp(void);
static void CommandReset(void);
static void CommandRadio(void);
static void CommandRadioId(void);
static void CommandCell(void);
static void CommandResetRadio(void);
static void CommandResetResponse(void);
static void CommandDeviceInfo(void);
static void CommandVersionInfo(void);
static void CommandVersionInfoResp(void);
static void CommandIdentifyFlash(void);
static void CommandRequestData(void);
//static void CommandRequestCellData(void);
static void CommandRequestControllerData(void);
static void CommandUpdResponse(void);
static void CommandRequestParameter(void);
static void CommandRequestParameterResp(void);
static void CommandUpdateConfig(void);
//static void CommandStartPair(void);
static void CommandRadioRfidAdrResp(void);
//static void CommandRadioConfigAdr(void);
static void CommandRadioConfigAdrRsp(void);
static void CommandChannel(void);
static void CommandPairingRequest(void);
static void CommandPairingResponse(void);
static void CommandBroadCastPairReq(void);
static void CommandBroadCastPairResp(void);
static void CommandBroadCastPairingPaired(void);
static void CommandReqTotalCells(void);
static void CommandExternalDevReqData(void);
static void CommandExternalDevUpdateShunt(void);
static void CommandExternalDevPairAck(void);
static void CommandExternalDevPair(void);
//static void CommandChangeCellId(void);
static void CommandChangeTotalCellsPaired(void);
static void CommandDumpFlashMemory(void);
//static void CommandEraseCellModuleFlash(void);
static void CommandSuspendResumeCellData(void);
//static void CommandGetCellResRef(void);
static void CommandSleepRadioChip(void);
static void CommandCalibrateAdc(void);
static void CommandCalibrateResp(void);
static void CommandGetCalibrateDataResp(void);
static void CommandResetOffset(void);
static void CommandAcknowledge(void);
static void CommandUnknown(void);
static void CommandNull(void);//char *str);
static void CommandFlashWrite(void);
static void CommandFlashRead(void);
static void CommandListPeers(void);
static void CommandCheckSumError(void);
static void CommandAdcGetCurrentBaseline(void);

extern uint8_t g_external_pairing_signal_status;

typedef void (*TCommandHandler)(void);
typedef struct {
	char              *commandCharacter;
	TCommandHandler    handler;
	char              *help;
} TCommand;

/*
 * Function     : GetArg
 * Description  :
 * Parameters   :
 * Returns      :
 */
static bool GetArg(char **arg)
{

  ESP_LOGD(PROCESS_COMMAND_TAG, "Get Arg");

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
	ESP_LOGD(PROCESS_COMMAND_TAG, "Get Int Arg");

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

static void reorderEndianness(uint8_t *dest, uint8_t *src, int len)
{
    uint8_t *p;
  p = dest;
  for (int i = len-1; i >=0; i--) {
    *p = src[i];
    p++;
  }
}

/*
 * Function     : parseDeviceIdSet
 * Description  : This is parsing the device Id without any cell id appended on it.
 * Parameters   : deviceId
 * Returns      : Bool
 */
static bool parseDeviceIdSet(uint64_t *deviceId)
{
    uint8_t buff[8];
    uint8_t length = 0;

    memset(deviceId, 0 ,8);
    if (!GetU8ArrayArg(buff, &length) || (length == 0)) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "srn no parameter. Get the mac address from the esp32" );
        return false;
    }

    reorderEndianness((uint8_t *)deviceId, buff, length);
    return true;
}


//static bool isPairingDisabled()
//{
//    pairing_app_message_e pairState;
//    pairState = get_pairing_status();
//    if ( pairState == PAIRING_DISABLE || pairState == PAIRING_COMPLETED  )
//    {
//        ESP_LOGD(PROCESS_COMMAND_TAG, "PAIRING state is: %d", pairState);
//        return true;
//    }else{
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Control module is currently in pairing state.");
//        return false;
//    }
//}

/*
 * Function     : convertToJsonFormat
 * Description  : Convert response to a json format for web service.
 *                Returns the updated json format.
 * Parameters   : Status, msg
 * Returns      : Updated json format to be used for web service
 */
static char* convert_to_json_format(bool status, char *msg) {

    cJSON *root;

    if (msg == NULL){
        ESP_LOGE(PROCESS_COMMAND_TAG,"updateToJsonFormat. %s",INVALID_PARAMETER);
        status = false;
        msg = INVALID_PARAMETER;
    }

    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "status", cJSON_CreateString((status) ? OK_STRING : ERR_STRING));
    cJSON_AddItemToObject(root, "msg", cJSON_CreateString(msg));

    if (s_command_result_buffer != NULL){
      cJSON_free(s_command_result_buffer);
    }
    s_command_result_buffer = cJSON_PrintUnformatted(root);

    cJSON_Delete(root);
    return s_command_result_buffer;
}

/*
 * Function     : convertToJsonFormat
 * Description  : Convert response to a json format for web service.
 *                Returns the updated json format.
 * Parameters   : Status, msg
 * Returns      : Updated json format to be used for web service
 */
static char* convert_to_json_format_config_type(bool status, int config_type) {

    cJSON *root;

    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "status", cJSON_CreateString((status) ? OK_STRING : ERR_STRING));
    cJSON_AddItemToObject(root, "controller_id", cJSON_CreateString(CtrlMngrGetDeviceSrn()));
    cJSON_AddItemToObject(root, "msg", cJSON_CreateNumber(config_type));

    if (s_command_result_buffer != NULL){
      cJSON_free(s_command_result_buffer);
    }
    s_command_result_buffer = cJSON_PrintUnformatted(root);

    cJSON_Delete(root);
    return s_command_result_buffer;
}

/*
 * Function     : checkControllerId
 * Description  : Checks the request control id from the actual control id.
 * Parameters   : requested control id.
 * Returns      : true / false
 */
static bool checkControllerId(char* reqId){

    char *controllerId;
    controllerId = CtrlMngrGetDeviceSrn();
    char *xbuffer;

    if(strcmp(reqId, controllerId) != 0)
    {
        ESP_LOGI(PROCESS_COMMAND_TAG, "Failed incorrect Serial number. Expected is: %s. Received is %s", controllerId, reqId);
        asprintf(&xbuffer,"Failed incorrect Serial numbers. Expected is: %s. Received is %s", controllerId, reqId);
        g_http_command_result = convert_to_json_format(false, xbuffer);
        free(xbuffer);
        return false;
    }
    return true;
}

static ProcessNumType_t requestingProcess(){
    char *taskName;
    taskName = pcTaskGetName(NULL);

    ESP_LOGI(PROCESS_COMMAND_TAG,"TaskName: %s", taskName);

    if (strcmp(taskName,"uart_radio") ==0){
        return PROCESSTYPE_RADIO;
    }else if ( strcmp(taskName,"uart_cell") == 0 ){
        return PROCESSTYPE_CELL;
    }else if (strcmp(taskName,"uart_bpu") == 0){
        return PROCESSTYPE_EXTERNAL;
    }else if ( strcmp(taskName,"control_manager") == 0 ){
        return PROCESSTYPE_CONTROL_MANAGER;
    }else if ( strcmp(taskName,"httpd") == 0 ){
        return PROCESSTYPE_HTTPD;
    }else{
        ESP_LOGE(PROCESS_COMMAND_TAG,"Invalid taskName: %s", taskName);
        return PROCESSTYPE_INVALID;
    }
}

static char* displayOffSetValues()
{
    cell_data_t *cellData;
    cJSON *root,*data, *cell;

    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "status", cJSON_CreateString(OK_STRING));
    cJSON_AddItemToObject(root, "results", data = cJSON_CreateArray());

    for (int x = 1; x <= CtrlMngrGetNumberCellsPaired(); x++){

      cellData = CtrlMngrGetCellData2(x);
      cJSON_AddItemToArray(data, cell = cJSON_CreateObject());

      cJSON_AddItemToObject(cell, "cell_id", cJSON_CreateNumber(cellData->cellid));
      cJSON_AddItemToObject(cell, "voltage_offset", cJSON_CreateNumber(cellData->voltage_offset));
      cJSON_AddItemToObject(cell, "temperature_offset", cJSON_CreateNumber(cellData->temperature_offSet));
      cJSON_AddItemToObject(cell, "resistance_offset", cJSON_CreateNumber(cellData->resistance_offSet));
  }

  if (s_command_result_buffer != NULL){
      cJSON_free(s_command_result_buffer);
  }

  s_command_result_buffer = cJSON_PrintUnformatted(root);
  cJSON_Delete(root);
  return s_command_result_buffer;

}

/*
 * Function     : convert_firmware_version
 * Description  : Converts the string fw version.
 *                Currently version format should be followed: X.YY.ZZ ( ex. 1.02.03 )
 * Parameters   : Status, msg
 * Returns      : Updated json format to be used for web service
 */
static bool convert_firmware_version(const char *string_ver, int *maj, int *min, int *bui, uint8_t size){

    int index = 3;
    char major_str[index];
    char minor_str[index];
    char build_str[index];
    char *receive_ver;
    bool ret = true;

    // version format should be 7, X.YY.ZZ ( ex. 1.02.03 )
    if (size == 7){
        receive_ver = (char*)malloc(size+1);
        memset(major_str, 0, sizeof(major_str)/sizeof(char));
        memset(minor_str, 0, sizeof(minor_str)/sizeof(char));
        memset(build_str, 0, sizeof(build_str)/sizeof(char));
        memset(receive_ver, 0, sizeof(char)*size);
        strcpy(receive_ver, string_ver);

        ESP_LOGD(PROCESS_COMMAND_TAG,"Receive version for conversion: %s", receive_ver);

        snprintf(major_str, index,"%c",receive_ver[0] );
        snprintf(minor_str, index,"%c%c",receive_ver[2],receive_ver[3] );
        snprintf(build_str, index,"%c%c",receive_ver[5],receive_ver[6] );


        ESP_LOGW(PROCESS_COMMAND_TAG,"major: %s", major_str);
        ESP_LOGW(PROCESS_COMMAND_TAG,"minor: %s", minor_str);
        ESP_LOGW(PROCESS_COMMAND_TAG,"build: %s", build_str);

        (*maj) = atoi(major_str);
        (*min) = atoi(minor_str);
        (*bui) = atoi(build_str);
        free(receive_ver);
    } else {
        ret = false;
    }
    return ret;
}

/*
 * Function     : reset_timer_control_shunt
 * Description  : Restarts the timer when either upd or xup command is received.
 * Parameters   : None
 * Returns      : None
 */
static void reset_timer_control_shunt()
{
    get_controller_system_fault(SYSTEMFAULT_BPU_COMMUNICATION_STATUS)->status = OK;
    if (esp_timer_is_active(s_external_device_command_time_out_hanlder)){
        ESP_ERROR_CHECK(esp_timer_stop(s_external_device_command_time_out_hanlder));
        ESP_ERROR_CHECK(esp_timer_start_once(s_external_device_command_time_out_hanlder, EXTERNAL_CMD_TIMEOUT));
    }else{
        ESP_ERROR_CHECK(esp_timer_start_once(s_external_device_command_time_out_hanlder, EXTERNAL_CMD_TIMEOUT));
    }
}




/*
 * Function     : sendCellToSleep
 * Description  : Send a temporary power down to a cell module
 * Parameters   : cellid
 *                sleepstatus: true to power down.
 * Returns      : None
 */
void SendCellToSleep(uint8_t cellid, bool sleepStatus)
{
    uint16_t data_value[2];
    cell_data_t *cellData;
    cellData = CtrlMngrGetCellData2(cellid);

    data_value[0] = (uint16_t)cellid;
    data_value[1] = (uint16_t)sleepStatus;
    uart_transmit_message("slp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

    cellData->cell_sleep_status = true;
    set_one_cell_module_to_sleep(true);
    ESP_LOGD(PROCESS_COMMAND_TAG, "send sleep cmd to cell id: %d", cellid);

}



/*
 * Function     : ResetParsing
 * Description  : ResetParsing
 * Parameters   :
 * Returns      :
 */
static void resetParsing(char* command)
{
  mParsePointer = command;
}

static const TCommand commandTable[] = {
	{ "hlp",    CommandHelp,  "none"  },
	{ "rdd",    CommandRadio, "Radio" },
    { "rai",    CommandRadioId, "Radio id" },
    { "cel",    CommandCell, "Cell" },
	{ "rst",    CommandReset, "Reset" },
	{ "rtp",    CommandResetResponse, "<none>" },
	{ "nfo",    CommandDeviceInfo, "Info" },
	{ "ver",    CommandVersionInfo, "Ver" },
	{ "vir",    CommandVersionInfoResp, "" },
	{ "idt",    CommandIdentifyFlash, "<id> [count]" },
	{ "upd",    CommandRequestData, "<id> <state> <shnt>" },
	{ "rpd",    CommandUpdResponse, "cellid, volt, temp, temp_ext current, resistance, shunt." },
//    { "upc",    CommandRequestControllerData, "<id> <bpustate> <fromcell> <tocell>" },
//    { "rcd",    CommandRequestCellData, "<id>" },
	{ "rsp",    CommandRequestParameter, " controllerid type <hi> <lo> cellid" },
	{ "rrp",    CommandRequestParameterResp, "<id> <status>" },
	{ "pst",    CommandStartPair,  "Start Pair" },
    { "srn",    CommandRadioSetRfidAdr,  "<id>" },
    { "rrn",    CommandRadioRfidAdrResp,  "1 or 0" },
    { "adr",    CommandRadioConfigAdr,  "<id> <id> <id>" },
    { "rad",    CommandRadioConfigAdrRsp,  "<id> <id> <id>" },
    { "chn",    CommandChannel,  "<chn no.>" },
	{ "prq",    CommandPairingRequest, "Cell module pair request" },
	{ "prp",    CommandPairingResponse, "supply id" },
	{ "bpr",    CommandBroadCastPairReq, "broadcast pairing request" },
	{ "brp",    CommandBroadCastPairResp, "<cell id>" },
	{ "bpp",    CommandBroadCastPairingPaired, "None" },
	// Serial command from BPU or and external device
	{ "xnc",    CommandReqTotalCells, "None" },
	{ "xrp",    CommandUpdateConfig, "configtype param1 param2"},
	{ "xup",    CommandExternalDevReqData, "None" },
	{ "xus",    CommandExternalDevUpdateShunt, "None" },
	{ "xak",    CommandExternalDevPairAck, "None" },
	{ "xpr",    CommandExternalDevPair, "None" },
	// Serial command from BPU or and external device
    // Start Engineering commands
//	{ "ecc",    CommandChangeCellId, "<target cell id> <new cell id>" },
	{ "etp",    CommandChangeTotalCellsPaired, "<total cells paired>" },
	{ "erf",    CommandDumpFlashMemory, "" },
	{ "ecb",    CommandAdcGetCurrentBaseline, "" },
//    { "eef",    CommandEraseCellModuleFlash, "" },
    { "esr",    CommandSuspendResumeCellData, "" },
//    { "egf",    CommandGetCellResRef, "" },
    { "rsl",    CommandSleepRadioChip, "" },
	// End Engineering commands
    { "cal",    CommandCalibrateAdc,"<target cell id> <type> <value>"},
    { "car",    CommandCalibrateResp,"<cell Id <configType>> <ReferenceOffset"},
    { "caa",    CommandGetCalibrateDataResp,"<cell Id> <volt offset> <resistance offset> <temperature offset>"},
    { "ccl",    CommandResetOffset,"<target cell id> <type>"},
	{ "ack",    CommandAcknowledge,"none"},
	{ "unk",    CommandUnknown,"none"},
    { "flw",    CommandFlashWrite, "" },
    { "flr",    CommandFlashRead, "" },
    { "rsm",    CommandResetRadio, "" },
    { "lsd",    CommandListPeers, "" },
    { "chk",    CommandCheckSumError, "" },
	{ 0,      CommandNull,  ""  } // Must be last
};

/*
 * Function     : SendBroadCastPairResp
 * Description  : Sends the brp response back to the msp430 radio chip
 * Parameters   :
 * Returns      :
 */
bool SendBroadCastPairResp(uint8_t numCells)
{
    int outString;
    char *xbuffer;
    uint16_t version;
    int major = 0, minor = 0, build = 0;
    const esp_app_desc_t *ver;
    ver = esp_ota_get_app_description();

    convert_firmware_version(ver->version, &major, &minor, &build, strlen(ver->version) );
    ESP_LOGI(PROCESS_COMMAND_TAG,"major: %d and minor : %d, build: %d", major, minor, build);
    version = ((major << 12 ) | (minor << 8)) | build;
    outString = asprintf(&xbuffer,"brp %d %d", numCells, version);
    ESP_LOGI(PROCESS_COMMAND_TAG, "CommandSendPairResponse: %s", xbuffer);
    if ( !UartTransmitMessage((uint8_t *)xbuffer, outString,  UART_NUM_RADIO) )
    {
        return false;
    }

    free(xbuffer);
    return true;
}

/*
 * Function     : SendBroadcastStartPair
 * Description  : Sends pst command to the msp430 radio chip
 * Parameters   : None
 * Returns      : None
 */
bool SendBroadCastStartPair(void)
{
    int outString;
    char *xbuffer;
    bool ret = true;

    outString = asprintf(&xbuffer,"pst");
    ESP_LOGI(PROCESS_COMMAND_TAG, "SendBroadcastStartPair: pst");
    if ( !UartTransmitMessage((uint8_t *)xbuffer, outString,  UART_NUM_RADIO) )
    {
        ret = false;
    }

    free(xbuffer);
    return ret;
}

static void CommandHelp(void)
{
    ESP_LOGD(PROCESS_COMMAND_TAG, "Help command"); //just a print to indicate we have entered help

    for (int i = 0; commandTable[i].commandCharacter != 0; i++)
    {
        char xbuffer[CELLBUFFERTRANSMITSIZE];
        char *ptrStyle = " -> ";

        memset(xbuffer, 0, sizeof(xbuffer)/sizeof(char));
        snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"%s %s %s",commandTable[i].commandCharacter, ptrStyle, commandTable[i].help );

        UartTransmitMessage((uint8_t *)&xbuffer, CELLBUFFERTRANSMITSIZE,  UART_NUM_EXTERNAL);

    }
}

/*
 * Function     : CommandReset
 * Description  : This command can reset the following.
 *                - Resets the ESP32 chip
 *                - Reset a specific cell module.
 *                - Resets all cell modules connected to this controller module.
 *
 * Parameters   : param1 Controller Id (remove param2 to reset the ESP32)
 *              : param2 Cell id to reset. Set to 0 if all cell id will be reset.
 * Returns      : None
 */
static void CommandReset(void)
{
    int param[1];
    char *reqControllerId;
    char *reset_msg;
    uint16_t data_value[1];

    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, MISSING_CONTROLLER_ID);
        g_http_command_result = convert_to_json_format(false, MISSING_CONTROLLER_ID);
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    // Suspend the control module from retrieving data from the cell modules.
    cell_data_suspend_task();
    vTaskDelay(1000/portTICK_PERIOD_MS);

    if ( !GetIntArg(&(param[0]) )){

        g_http_command_result = convert_to_json_format(true, "ESP to reset");
        CtrlMngrRestartController();
    } else {

        if (param[0] == CELLID_ZERO){

            ESP_LOGW(PROCESS_COMMAND_TAG, "Resetting all cell modules");
            for (int x = 1; x <= CtrlMngrGetNumberCellsPaired(); x++){
                ESP_LOGW(PROCESS_COMMAND_TAG, "CommandReset cellid %d", x);
                data_value[0] = x;
                uart_transmit_message("rst", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
                vTaskDelay(500/portTICK_PERIOD_MS);
            }
            g_http_command_result = convert_to_json_format(true, "Resets all cell modules.");
        }else{

            ESP_LOGW(PROCESS_COMMAND_TAG, "CommandReset cellid %d", param[0]);

            char *msg = "Reset cellid";
            asprintf(&reset_msg, "%s %d", msg, param[0] );
            data_value[0] = param[0];

            if (uart_transmit_message("rst", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL)){
                g_http_command_result = convert_to_json_format(true, reset_msg);
            } else {
                g_http_command_result = convert_to_json_format(false, reset_msg);
            }
            free(reset_msg);
        }
    }

    vTaskDelay(5000/portTICK_PERIOD_MS);
    cell_data_resume_task();
}

/*
 * Function     : CommandRadio
 * Description  : This command sends command to the radio chip.
 *
 * Parameters   : variable
 * Returns      : None
 */
static void CommandRadio(void)
{
    char *cmd;
    int param[mCommandLineArguments-1];
    char *xbuffer;
    int outString=0;
    char *s;

    if (!GetArg(&cmd) ) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "error");
        return;

    } else {
        ESP_LOGW(PROCESS_COMMAND_TAG, "cmd: %s", cmd );
        outString += asprintf(&xbuffer, "%s", cmd);
        for (int i = 0; i < mCommandLineArguments-1; i++) {
            if ( !GetIntArg(&(param[i]) )){
                return;
            }
            ESP_LOGW(PROCESS_COMMAND_TAG, "param%d: %d", i, param[i] );

            outString += asprintf(&s, " %d", param[i]);
            strcat(xbuffer, s);
            free(s);
        }
        ESP_LOGW(PROCESS_COMMAND_TAG, "outstring %d", outString );

        ESP_LOGW(PROCESS_COMMAND_TAG, "Send command to radio %s", xbuffer);
        UartTransmitMessage((uint8_t *)xbuffer, outString,  UART_NUM_RADIO);
        g_http_command_result = convert_to_json_format(true, "Sent command to radio");

    }
    free(xbuffer);

}

/*
 * Function     : CommandRadio
 * Description  : This command sends command to the radio chip.
 *
 * Parameters   : variable
 * Returns      : None
 */
static void CommandRadioId(void)
{
    char *cmd;
    char *id;
    int param[mCommandLineArguments-2];
    char *xbuffer;
    int outString=0;
    char *s;

    if (!GetArg(&cmd) || !GetArg(&id)) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "error");
        return;

    } else {
        ESP_LOGW(PROCESS_COMMAND_TAG, "cmd: %s %s", cmd, id );
        outString += asprintf(&xbuffer, "%s %s", cmd, id);
        for (int i = 0; i < mCommandLineArguments-2; i++) {
            if ( !GetIntArg(&(param[i]) )){
                return;
            }
            ESP_LOGW(PROCESS_COMMAND_TAG, "param%d: %d", i, param[i] );
            outString += asprintf(&s, " %d", param[i]);
            strcat(xbuffer, s);
            free(s);

        }
        ESP_LOGW(PROCESS_COMMAND_TAG, "outstring %d", outString );

        ESP_LOGW(PROCESS_COMMAND_TAG, "Send command to radio %s", xbuffer);
        UartTransmitMessage((uint8_t *)xbuffer, outString,  UART_NUM_RADIO);
        g_http_command_result = convert_to_json_format(true, "Sent command to radio");

    }
    free(xbuffer);

}

/*
 * Function     : CommandCell
 * Description  : This command sends a command to the cells.
 *
 * Parameters   : variable
 * Returns      : None
 */
static void CommandCell(void)
{
    char *cmd;
    char *params="";
    int param[1];
    char xbuffer[CELLBUFFERTRANSMITSIZE];
    //int outString=0;
    //memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);


    if (!GetArg(&cmd)) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "error");
        return;

    } else {
        ESP_LOGW(PROCESS_COMMAND_TAG, "cmd: %s", cmd );
        //snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "%s", cmd);

        //outString += asprintf(&xbuffer, "%s", cmd);
        for (int i = 0; i < mCommandLineArguments-1; i++) {
            if ( !GetIntArg(&(param[0]))){
                return;
            }
            //ESP_LOGW(PROCESS_COMMAND_TAG, "param%d: %d", i, param[i] );
            char *s = "";
//            outString += asprintf(&s, " %d", param[i]);
            asprintf(&s, " %d", param[0]);

            strcat(params, s);
            free(s);

        }
//        ESP_LOGW(PROCESS_COMMAND_TAG, "outstring %d", outString );
        snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "%s%s", cmd, params);

        ESP_LOGW(PROCESS_COMMAND_TAG, "Send %s command to cell ", xbuffer);
        ESP_LOGW(PROCESS_COMMAND_TAG, "Length %d ", strlen(xbuffer));

        UartTransmitMessage((uint8_t*)xbuffer, CELLBUFFERTRANSMITSIZE,  UART_NUM_CELL);

        g_http_command_result = convert_to_json_format(true, "Send command to cell ");

    }
    free(xbuffer);


}

/*
 * Function     : CommandResetRadio
 * Description  : This command resets the radio module (MSP430 chip)
 * Parameters   : param1 Controller Id
 * Returns      : None
 */
static void CommandResetRadio(void)
{
    char *reqControllerId;

    if ( !GetArg(&reqControllerId) ){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Missing controller id.");
        return;
    }

    if (!checkControllerId(reqControllerId)){
        return;
    }

    ESP_LOGI(PROCESS_COMMAND_TAG, "CommandResetRadio");


    char *rst = "rst";
    char *msg = "reset radio";
    char *bpuMsg;
    if ( UartTransmitMessage((uint8_t*)rst, 5,  UART_NUM_RADIO) ){
        bpuMsg = convert_to_json_format(true, msg);
    } else {
        bpuMsg = convert_to_json_format(false, TRANSMITRADIOERROR);
    }

    if (requestingProcess() == PROCESSTYPE_EXTERNAL){
        UartTransmitMessage((uint8_t*)bpuMsg, strlen(bpuMsg), UART_NUM_EXTERNAL);
    }else if(requestingProcess() == PROCESSTYPE_HTTPD){
        g_http_command_result = bpuMsg;
    }
}

static void CommandListPeers(void)
{
    int outString;
    char *xbuffer;
    char *reqControllerId;

    char *msg = "Requested list peers";

    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Missing controller id.");
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    g_http_command_result = convert_to_json_format(true, msg);

    outString = asprintf(&xbuffer,"lsd" );
    UartTransmitMessage((uint8_t *)xbuffer, outString,  UART_NUM_RADIO);
    free(xbuffer);
}

static void CommandCheckSumError(void)
{
    control_system_alarm_t *info;
    info = control_system_alarm();

    info->checksum_monitor.counter_error++;

    ESP_LOGW(PROCESS_COMMAND_TAG,"Checksum error from controller to cell modules. Checksum error counter: %d. Checksum counter: %d",
            info->checksum_monitor.counter_error,
            info->checksum_monitor.counter);
}

/*
 * Function     : CommandAdcGetCurrentBaseline
 * Description  : Calibrates the high and low baselines for the selected current type.
 *              : IMPORTANT NOTE: When acquiring the current baseline, the current sensor type
 *                should not be connected to any live wires.
 * Parameters   :
 * Returns      :
 */
static void CommandAdcGetCurrentBaseline(void)
{
    uint16_t adc_baseline_low =0, adc_voltage_low =0;
    uint16_t adc_baseline_high =0, adc_voltage_high =0;
    char *xbuffer;

    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandAdcGetCurrentBaseline");


    // Calibration for LOW CHANNEL
    if ( !adc_calibrate_baseline(&adc_baseline_low, &adc_voltage_low, ADC2_CHANNEL_LOW) ) {
        ESP_LOGE(PROCESS_COMMAND_TAG, "%s",INVALID_CURRENT_SENSOR);
        g_http_command_result = convert_to_json_format(false, INVALID_CURRENT_SENSOR);
        return;
    }

    // Calibration for HIGH CHANNEL
    if ( !adc_calibrate_baseline(&adc_baseline_high, &adc_voltage_high, ADC2_CHANNEL_HIGH) ) {
        ESP_LOGE(PROCESS_COMMAND_TAG, "%s",INVALID_CURRENT_SENSOR);
        g_http_command_result = convert_to_json_format(false, INVALID_CURRENT_SENSOR);
        return;
    }

    asprintf(&xbuffer, "adc_baseline_high is %d, adc_baseline_low is %d", adc_baseline_high, adc_baseline_low );
    g_http_command_result = convert_to_json_format(true, xbuffer);
    free(xbuffer);
}


void CommandResetResponse(void)
{
    int cellid;

    if (!GetIntArg(&(cellid) )){
        return;
    }else{
        ESP_LOGW(PROCESS_COMMAND_TAG, "Cell id %d resets.", cellid);
    }
}

/*
 * Function     : CommandDeviceInfo
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void CommandDeviceInfo(void)
{
    char *msg = "Requesting radio info.";
    char *reqControllerId;

    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, MISSING_CONTROLLER_ID);
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    char *nfo = "nfo";
    UartTransmitMessage((uint8_t*)nfo, strlen(nfo),  UART_NUM_RADIO);
    g_http_command_result = convert_to_json_format(true, msg);
}

/*
 * Function     : CommandVersionInfo
 * Description  : Request version info of radio module, controller and cell module.
 * Parameters   : Controller id
 *                param1
 *                  None    -> Retrieves controller version
 *                  0       -> Retrieves radio version
 *                  1       -> Retrieves all cell version
 * Returns      : None
 */
static void CommandVersionInfo(void)
{
    int cellId;
    char xbuffer[CELLBUFFERTRANSMITSIZE];
    const esp_app_desc_t *fwVer;
    char *ver = "ver";
    char *bpuMsg;
    char *reqControllerId;
    char *controllerfw;

    if ( !GetArg(&reqControllerId)){
        g_http_command_result = convert_to_json_format(false, MISSING_CONTROLLER_ID );
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);

    if ( !GetIntArg(&(cellId)) ){
        // cellId as null will retrieve the controller version.
        fwVer = esp_ota_get_app_description();
        asprintf(&controllerfw,"%s, %s, %s",fwVer->version,fwVer->date, fwVer->time);
        bpuMsg = convert_to_json_format(true, controllerfw);
        ESP_LOGW(PROCESS_COMMAND_TAG,"Controller module version: %s", controllerfw);

       if (requestingProcess() == PROCESSTYPE_EXTERNAL){
           UartTransmitMessage((uint8_t*)bpuMsg, strlen(bpuMsg),  UART_NUM_EXTERNAL);
       }else if(requestingProcess() == PROCESSTYPE_HTTPD){
           g_http_command_result = bpuMsg;
       }
       free(controllerfw);

    }else if ( cellId == 0 ){
       // Retrieve version info of the radio module.
       ESP_LOGW(PROCESS_COMMAND_TAG,"CommandVersionInfo, Retrieving radio fw version");
       snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "%s", ver);
       UartTransmitMessage((uint8_t*)xbuffer, CELLBUFFERTRANSMITSIZE,  UART_NUM_RADIO);
       g_http_command_result = convert_to_json_format(true, "Retrieving firmware version of radio module.");

     }else{
         // Retrieve version info of all cell modules.
        uint16_t data_value[1];
        cell_data_suspend_task();
        vTaskDelay(500/portTICK_PERIOD_MS);
        for (uint16_t x = 1; x <= CtrlMngrGetNumberCellsPaired(); x++){
            ESP_LOGW(PROCESS_COMMAND_TAG,"CommandVersionInfo, Retrieving cell fw version of cell id: %d",x);
            data_value[0] = x;
            uart_transmit_message("ver", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
            vTaskDelay(500/portTICK_PERIOD_MS);
        }
       g_http_command_result = convert_to_json_format(true, "Retrieving firmware version of all cell modules.");
   }
}
/*
 * Function     : CommandVersionInfoResp
 * Description  : Handles the version response from either the radio module or cell modules
 *                and transmit it back to external device.
 * Parameters   : None
 * Returns      : None
 */
static void CommandVersionInfoResp(void){
    char *verInfo;
    char *month;
    int day=0;
    int year=0;
    int param[5];
    cell_data_t *cell_data;
    ControllerDeviceInfo_t *device_info;

    if (requestingProcess() == PROCESSTYPE_CELL){
        if (!GetIntArg(&param[0]) || !GetIntArg(&param[1]) || !GetIntArg(&param[2]) || !GetIntArg(&param[3]) || !GetIntArg(&param[4])){
            ESP_LOGW(PROCESS_COMMAND_TAG,"CommandVersionInfoResp from cell module. %s", INVALID_PARAMETER);
            return;
        }

        if (checksum_receive(param, sizeof(param)/sizeof(param[0])) == CHECKSUM_ERROR){
            return;
        }

        cell_data = CtrlMngrGetCellData2(param[0]);
        snprintf(cell_data->fwVer,12 ,"%d.%d.%d",param[1],param[2],param[3]);
        ESP_LOGW(PROCESS_COMMAND_TAG,"CommandVersionInfoResp. Cell id: %d, fw ver: %s",cell_data->cellid, cell_data->fwVer);

        if (param[0] == CtrlMngrGetNumberCellsPaired()){
            cell_data_resume_task();
        }

    }else if (requestingProcess() == PROCESSTYPE_RADIO){
        if (!GetArg(&verInfo) || !GetArg(&month) || (!GetIntArg(&(day))) || (!GetIntArg(&(year)))){
            ESP_LOGW(PROCESS_COMMAND_TAG,"CommandVersionInfoResp, %s.",INVALID_PARAMETER);
            return;
        }

        device_info = CtrlMngrControlInfo();
        snprintf(device_info->radio_fw_version,sizeof(device_info->radio_fw_version), "%s, Build date: %s %d, %d",verInfo, month, day, year);
        ESP_LOGI(PROCESS_COMMAND_TAG,"Radio fw: %s",device_info->radio_fw_version);

    }else{
        ESP_LOGE(PROCESS_COMMAND_TAG,"Process type invalid!");
    }
}

/*
 * Function     : CommandRadioSetRfidAdr
 * Description  : Command (srn) to set the RFID Address of the radio module.
 *              : Wait for the rrn response from the msp430 chip to complete the settings.
 * Parameters   : deviceid: Adress to set, if NULL, take the controller mac address.
 * Returns      : None
 */
void CommandRadioSetRfidAdr(void)
{
    int outstring;
    char *xbuffer;
    uint64_t deviceid;

    if(!parseDeviceIdSet(&deviceid)) {
        // This will utilize the mac address as the device serial number
        outstring = asprintf(&xbuffer, "srn %s", CtrlMngrGetDeviceSrn());
        ESP_LOGW(PROCESS_COMMAND_TAG,"Setting mac address as the rf id.");
    }else{
        // device id is set as a parameter
        ESP_LOGW(PROCESS_COMMAND_TAG,"Setting rfid address.");
        outstring = asprintf(&xbuffer,"srn %"PRId64,deviceid);
    }

    UartTransmitMessage((uint8_t*)xbuffer, outstring,  UART_NUM_RADIO);
    g_http_command_result = convert_to_json_format(true, "Setting rfid address.");

    free(xbuffer);
}
/*
 * Function     : CommandRadioRfidAdrResp
 * Description  : A command response (rrn) from CommandRadioSetRfidAdr (srn).
 *                This response is from the radio module.
 * Parameters   : Result. 1 as successful, 2 not successful.
 * Returns      : None
 */
static void CommandRadioRfidAdrResp(void)
{
    int result;

    if (!GetIntArg(&result)){
        ESP_LOGE(PROCESS_COMMAND_TAG,"CommandRadioRfidAdrResp, invalid parameter");
        return;
    }

    if ( result == 1 ){
        ESP_LOGW(PROCESS_COMMAND_TAG,"Setting RFID Address completed.");
        FlashWrite(m_NVM_KeyString[NVM_DEVICE_SERIAL_NUMBER_FLAG], 1);
    }else{
        ESP_LOGE(PROCESS_COMMAND_TAG,"Setting RFID Address not correct. Try re-sending srn command again.");
    }
}

/*
 * Function     : ProcessCommandConfigureAddress
 * Description  : This conmmand configures the radio module configuration address.
 * Parameters   : controller id.
 *                conveyor: If null, default will be set to 1.
 *                position: If null, default will be set to 0.
 *                frame   : If null, default will be set to 0.
 * Returns      : None
 */
void CommandRadioConfigAdr(void)
{
    int conveyor = 0;
    int position = 0;
    int frame = 0;
    int outstring;
    char *xbuffer;
    char *reqControllerId;

    if ( !GetArg(&reqControllerId)){
        g_http_command_result = convert_to_json_format(false, MISSING_CONTROLLER_ID );
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    if (!GetIntArg(&conveyor) || !GetIntArg(&position) || !GetIntArg(&frame)){
        // Retrieving the current radio rf address
        outstring = asprintf(&xbuffer, "adr %d %d %d",1, 0, 0 );
    }else{
        // Setting radio rf address
        outstring = asprintf(&xbuffer, "adr %d %d %d",conveyor, position, frame );
    }
    UartTransmitMessage((uint8_t*)xbuffer, outstring,  UART_NUM_RADIO);

    free(xbuffer);
}

/*
 * Function     : CommandRadioConfigAdrRsp
 * Description  : A command response (rad) from the CommandRadioConfigAdr (adr).
 *                This response is sent by the radio module.
 * Parameters   : Result. 1 as successful, 2 not successful.
 * Returns      : None
 */
static void CommandRadioConfigAdrRsp(void)
{
    int result;

    if (!GetIntArg(&result)){
        ESP_LOGE(PROCESS_COMMAND_TAG,"CommandRadioConfigAdrRsp, invalid parameter");
        return;
    }

    if ( result == 1 ){
        ESP_LOGW(PROCESS_COMMAND_TAG,"Setting of config Address completed.");
//        CtrlMngrWriteToFlash(NVM_DEVICE_SERIAL_NUMBER, 1);
    }else{
        ESP_LOGE(PROCESS_COMMAND_TAG,"Setting of config Address not correct. Try resending adr command again.");
    }
}

/*
 * Function     : CommandChannel
 * Description  : Command to set the radio channel via serial or http.
 * Parameters   : controller id.
 *                param0: Channel
 *                param1: Settings. Set 1 to save radio channel to the radio module flash memory otherwise
 *                        0 or NULL.
 * Returns      :
 */
static void CommandChannel(void)
{
    int param[2], outstring;
    char *xbuffer;
    char *msg = "chn";
    char *reqControllerId;

    if ( !GetArg(&reqControllerId)){
        g_http_command_result = convert_to_json_format(false, MISSING_CONTROLLER_ID );
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    if ( !GetIntArg(&(param[0])) ) {
        outstring = asprintf(&xbuffer,"%s",msg );
    }else if (!GetIntArg(&(param[1]))){
        outstring = asprintf(&xbuffer,"%s %d",msg, param[0] );
    }else{
        outstring = asprintf(&xbuffer,"%s %d %d",msg, param[0], param[1] );
    }

    UartTransmitMessage((uint8_t*)xbuffer, outstring,  UART_NUM_RADIO);

    free(xbuffer);
}

/*
* Function     : CommandIdentifyFlash
* Description  : To identify the controller module or the cell module by flashing an led in the controller or cell module.
*                This process the commands coming from serial, http or radio module.
* Parameters   : Controller Id if coming from serial or http only. No need of controller id if it is coming from radio module.
*                param[0]: Cell id OR 0 to identify the controller module
*                param[1]: Flashing counter.
* Returns      :
*/
static void CommandIdentifyFlash(void)
{
    int param[2];
    char *reqControllerId;
    char *msg = "Identify led command.";
    uint16_t data_value[2];

    ProcessNumType_t process_type = requestingProcess();

    if (process_type == PROCESSTYPE_EXTERNAL || process_type == PROCESSTYPE_HTTPD){

        if ( !GetArg(&reqControllerId)){
            g_http_command_result = convert_to_json_format(false, MISSING_CONTROLLER_ID );
            return;
        }

        if (!checkControllerId(reqControllerId)){
           return;
        }
    }else if (process_type != PROCESSTYPE_RADIO){
        ESP_LOGE(PROCESS_COMMAND_TAG, "CommandIdentifyFlash. Not a valid process type for idt.");
        return;
    }

    if ( !GetIntArg(&(param[0]))|| !GetIntArg(&(param[1])) )
    {
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandIdentifyFlash. Invalid parameters.");
        g_http_command_result = convert_to_json_format(false,INVALID_PARAMETER);
        return;
    }

    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandIdentifyFlash. param[0]: %d, param[1]: %d",param[0], param[1]);

    if (param[0] != 0){

        data_value[0] = (uint16_t)param[0];
        data_value[1] = (uint16_t)param[1];

        uart_transmit_message("idt", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
        g_http_command_result = convert_to_json_format(true,msg);
        if (process_type == PROCESSTYPE_EXTERNAL){
            UartTransmitMessage((uint8_t*)g_http_command_result, strlen(g_http_command_result),  UART_NUM_EXTERNAL);
        }

    } else {
        g_alarm_led_idt_cntr = param[1];
        g_alarm_led |= ALARM_LED_IDT;
        g_http_command_result = convert_to_json_format(true,msg);
        if (process_type == PROCESSTYPE_EXTERNAL){
            UartTransmitMessage((uint8_t*)g_http_command_result, strlen(g_http_command_result),  UART_NUM_EXTERNAL);
        }
    }
}

/*
 * Function     : CommandRequestData
 * Description  : Upd command received from msp430, requesting for cell data.
 * Parameters   :
 * Returns      :
 */
static void CommandRequestData(void)
{
    int param[3], outstring;
    char *xbuffer;
    cell_data_t *cellData;

    if ( !GetIntArg(&(param[0]) ) || !GetIntArg(&(param[1])) || !GetIntArg(&(param[2])) ) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandRequestData parameter missing");
        return;
    }

    if ( param[0] > CtrlMngrGetNumberCellsPaired() || param[0] <= 0 ){

        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandRequestData. Incorrect Cell-ID. Trying to request a non-existing cell id. max cell id: %d",
                CtrlMngrGetNumberCellsPaired());
        return;
    }

    if ( (uint8_t)param[1] >= BPU_STATE_TOTAL )
    {
        ESP_LOGW(PROCESS_COMMAND_TAG,"Invalid BPU STATE received. actual bpu state: %d. Expected val: 0 to 3", param[1]);
        return;
    }

    ESP_LOGD(PROCESS_COMMAND_TAG, "Received UPD command from msp430. upd %d %d %d",param[0], param[1], param[2]);
    reset_timer_control_shunt();

    cellData = CtrlMngrGetCellData2(param[0]);

//    char xbuffer2[CELLBUFFERTRANSMITSIZE];
    outstring = 0;
    char *rpdResp = "rpd";

    // If the cell not responding, do not respond to the upd request from the BPU
    // Control module will try to reset the cell module that it's not responding. See CtrlMngrAnalysedCellMod().
    if (cellData->cell_active_failure_cntr > MAX_FAILURE_COUNT)
    {
        ESP_LOGE(PROCESS_COMMAND_TAG,"Cell id: %d not updated. Failed to retrieve cell data for %dth times.", cellData->cellid, cellData->cell_active_failure_cntr );
        return;
    }

    cellData->bpu_status = param[1];
    cellData->control_shunt = param[2];

    outstring = asprintf(&xbuffer,"%s %d %d %d %d %d %d %d %d %d %d",
            rpdResp,
            cellData->cellid,
            cellData->volt,
            cellData->resistance,
            cellData->current,
            cellData->ntc_res,
            cellData->ntc_res_external,
            cellData->ntc_res_B,
//            cellData->ntc_res_external_B,
            cellData->cell_alarm_status,
            cellData->cell_shunt_status,
            cellData->cell_sleep_request );


    ESP_LOGD(PROCESS_COMMAND_TAG, "Sending to msp430: %s",xbuffer);
    UartTransmitMessage((uint8_t*)xbuffer, outstring,  UART_NUM_RADIO);

    free(xbuffer);
}

///*
// * Function     : CommandRequestControllerData
// * Description  : Upc command received from msp430, requesting for cell data.
// * Parameters   :
// * Returns      :
// */
//static void CommandRequestControllerData(void)
//{
//    int bpuStatus, outstring;
//    char *xbuffer;
//
//    char *reqControllerId;
//
//    if ( !GetArg(&reqControllerId)){
//        g_http_command_result = convert_to_json_format(true,"Invalid controller ID");
//        return;
//    }
//
//    if (!checkControllerId(reqControllerId)){
//       return;
//    }
//
//    cell_data_t *cellData;
//    int rssi = 0; // For serial communication, rssi level is set to 0.
//    cJSON *root, *data, *cell;
//    int numCells;
//
//    if (GetPairingStatus()!=PAIRING_DISABLE){
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Controller is currently in pairing state. Retrieval of cell data not permitted." );
//        return;
//    }
//
//    if ( !GetIntArg(&(bpuStatus))){
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Invalid parameter. No Bpu Status");
//    }
//
////    if ( !GetIntArg(&(fromCellId)) || !GetIntArg(&(toCellId))) {
//    if ( !GetIntArg(&(numCells)) ) {
//
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Retrieving all cell modules in this controller.");
////        fromCellId = 1;
////        toCellId = CtrlMngrGetNumberCellsPaired();
//        numCells = CtrlMngrGetNumberCellsPaired();
//    } else {
////        if (fromCellId > toCellId){
////            ESP_LOGW(PROCESS_COMMAND_TAG, "toCellId should be greater than fromCellId. fromCellId: %d, toCellId: %d",fromCellId,toCellId );
////            return;
////        }
//
////        if (fromCellId == 0){
////            ESP_LOGW(PROCESS_COMMAND_TAG, "fromCellId should not be zero.");
////            return;
////        }
//
//        if (numCells > CtrlMngrGetNumberCellsPaired()){
//            ESP_LOGW(PROCESS_COMMAND_TAG, "numCells is greater than the total number of cells connected to this controller.");
//            return;
//        }
//    }
//
//    ESP_LOGW(PROCESS_COMMAND_TAG, "Received UPC command from msp430. upc %d", numCells);
//
//    ESP_LOGD(PROCESS_COMMAND_TAG,"External device retrieving cell data from %d cells.", numCells );
//    char *rpdResp = "rpd";
//
//    outstring = 0;
//    ESP_LOGI(PROCESS_COMMAND_TAG, "Send to msp430: %s ",rpdResp );
//
////    outstring = asprintf(&xbuffer,"%s %d ",
////            rpcResp,
////            (toCellId - fromCellId) + 1 );
////    UartPartialTransmitMessage((uint8_t *)xbuffer, outstring, UART_NUM_RADIO_CHIP);
//
//    for (int x = 1; x <= numCells; x++){
//
//        cellData = CtrlMngrGetCellData2(x);
//
//        cellData->bpu_status = bpuStatus;
//
//        outstring = asprintf(&xbuffer,"%s %d %d %d %d %d %d %d %d %d %d",
//                    rpdResp,
//                    cellData->cellid,
////                    cellData->status,
//                    cellData->volt,
//                    cellData->resistance,
//                    cellData->current,
//                    cellData->ntc_res,
//                    cellData->ntc_res_external,
//                    cellData->ntc_res_B,
//        //            cellData->ntc_res_external_B,
//                    cellData->cell_shunt_status,
//                    cellData->cell_alarm_status,
//                    cellData->cell_sleep_request );
//
////        asprintf(&g_http_command_result, "%s ", xbuffer);
////        ESP_LOGW(PROCESS_COMMAND_TAG, "Sending to msp430: %s",xbuffer);
////        UartTransmitMessage((uint8_t*)xbuffer, outstring,  UART_NUM_RADIO_CHIP);
//
//        if (requestingProcess() == PROCESSTYPE_BPU){
//            ESP_LOGW(PROCESS_COMMAND_TAG,"Transmitting cell data back to external device");
//            UartTransmitMessage((uint8_t*)xbuffer, outstring, UART_NUM_EXTERNAL_DEVICE);
//        }else if (requestingProcess() == PROCESSTYPE_HTTPD){
//            asprintf(&g_http_command_result, "%s ", xbuffer);
//        }else if (requestingProcess() == PROCESSTYPE_RADIO){
//            ESP_LOGW(PROCESS_COMMAND_TAG, "Sending to msp430: %s",xbuffer);
//            UartTransmitMessage((uint8_t*)xbuffer, outstring,  UART_NUM_RADIO_CHIP);
//        }
//
//        vTaskDelay(800/portTICK_PERIOD_MS);
//
//    }
//
////    char *end = "";
////    if (requestingProcess() == PROCESSTYPE_BPU){
////        ESP_LOGW(PROCESS_COMMAND_TAG,"Transmitting cell data back to external device");
////        UartTransmitMessage((uint8_t *)end, 0, UART_NUM_EXTERNAL_DEVICE);
////        ESP_LOGW(PROCESS_COMMAND_TAG,"Transmission complete.");
////    }else if (requestingProcess() == PROCESSTYPE_RADIO){
////        ESP_LOGW(PROCESS_COMMAND_TAG,"Transmitting cell data back to radio");
////        UartTransmitMessage((uint8_t *)end, 0, UART_NUM_RADIO_CHIP);
////        ESP_LOGW(PROCESS_COMMAND_TAG,"Transmission complete.");
////    }
//    free(xbuffer);
//}

/*
 * Function     : CommandRequestCellData
 * Description  : To get the current cell data from the controller via http server
 * Parameters   :
 * Returns      :
 */
//static void CommandRequestCellData(void)
//{
//    int param[1];
//    CellData_t *cellData;
//
//    char *reqControllerId;
//
//    if ( !GetArg(&reqControllerId)){
//        m_CommandResult = updateToJsonFormat(false, MISSING_CONTROLLER_ID );
//        return;
//    }
//
//    if (!checkControllerId(reqControllerId)){
//       return;
//    }
//
//    ESP_LOGI(PROCESS_COMMAND_TAG, "Requesting Cell Data.");
//
//    if ( !GetIntArg(&(param[0]) )) {
//        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandRequestCellData parameter missing");
//    }
//
//    if ( param[0] > CtrlMngrGetNumberCellsPaired() || param[0] < 0 ){
//
//        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandRequestCellData. Incorrect Cell-ID. Trying to request a non-existing cell id. max cell id: %d",
//                CtrlMngrGetNumberCellsPaired());
//    }
//
//    cellData = CtrlMngrGetCellData2(param[0]);
//
//    char *command = "rpd";
//
//    if (cellData->cellActiveFailureCntr > MAX_FAILURE_COUNT)
//    {
//        ESP_LOGE(PROCESS_COMMAND_TAG,"Cell id: %d not responding for some time now.", cellData->cellid);
//        asprintf(&s_converted_json_result,"Cell id: %d not responding for some time now.", cellData->cellid);
//
//    }else{
//        asprintf(&s_converted_json_result,"%s %d %d %d %d %d %d %d %d %d %d %d ",
//                command,
//                cellData->cellid,
//                cellData->volt,
//                cellData->resistance,
//                cellData->current,
//                cellData->ntcRes,
//                cellData->NtcResistanceEXT,
//                cellData->ntcRes_B,
//                cellData->NtcResistanceEXT_B,
//                cellData->cellShuntStatus,
//                cellData->cellAlarmStatus,
//                cellData->cellSleepRequest );
//    }
//    m_CommandResult = s_converted_json_result;
//
//}


/*
 * Function     : CommandUpdResponse
 * Description  : rpd command. A response from the cell module. This contains cell data
 *                to be stored in the control module.
 * Parameters   :
 * Returns      :
 */
static void CommandUpdResponse(void){

    const uint8_t num = 9;
    int param[num];
    cell_data_t *cellData;

    for (int x =0; x < num; x++){
        if ( !GetIntArg(&(param[x]) ) ){
            ESP_LOGW(PROCESS_COMMAND_TAG, "CommandUpdResponse param[%d] is invalid.", x);
            return;
        }

        if ( param[x] < 0 )
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandUpdResponse. Incorrect Parameter");
    }

    // Check that the received data is from the correct requested cell id.
    if ( param[0] != g_celldata_id_Cntr ){
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandUpdResponse. Incorrect cell id. Expected cell id: %d, Actual cell id: %d",g_celldata_id_Cntr, param[0]);
        return;
    }

    ESP_LOGD(PROCESS_COMMAND_TAG, "CommandUpdResponse from cell id: %d", param[0]);
    cellData = CtrlMngrGetCellData2(param[0]);

    if (cellData == NULL){
        ESP_LOGE(PROCESS_COMMAND_TAG, "Non existing cell data");
        return;
    }

    if (checksum_receive(param, sizeof(param)/sizeof(param[0])) == CHECKSUM_ERROR){
        return;
    }

//    cellData.cellid             = param[0]; // id
    cellData->status             = true;
    cellData->volt               = param[1]; // volt
    cellData->ntc_res             = param[2]; // temp
    cellData->ntc_res_B           = NTC_B_CONSTANT; // temp_b
    cellData->ntc_res_external   = param[3]; // temp_ext
    cellData->ntc_res_external_B = NTC_B_CONSTANT; // temp_ext_b
    cellData->resistance         = param[4]; // resistance
    cellData->cell_shunt_status    = param[5]; // shunt status
    cellData->cell_alarm_status    = param[6]; // alarm status
    cellData->cell_sleep_request    = param[7]; // sleep request status

    // Control module will store the measured current only in cell id 1.
    cellData->current = param[0] == 1 ? adc_get_current() : -999;

#ifdef EXTERNAL_SWITCH
    //////////////////////////////
    //if(param[0] == 1)
    {
        if(cellData->volt < 3000)
        {
            LowCellVoltcount++;
            //gpio_set_level(GPIO_IO_OUTPUT1, HIGH);
            //gpio_set_level(GPIO_IO_OUTPUT2, HIGH);
        }
        else if(cellData->volt > 3501)
        {
            HiCellVoltcount++;
        }
        else
        {
            //gpio_set_level(GPIO_IO_OUTPUT1, LOW);
            //gpio_set_level(GPIO_IO_OUTPUT2, LOW);
        }
    }
    if(g_cell_timeout_Cntr > 0)//if there is any cell no response then shut off the switch
    {
        gpio_set_level(GPIO_IO_OUTPUT2, HIGH);
        gpio_set_level(GPIO_IO_OUTPUT1, HIGH);
    }
    if(LowCellVoltcount > 0)//any cell over discharged
    {
        gpio_set_level(GPIO_IO_OUTPUT2, HIGH);
        if(HiCellVoltcount > 0)//any cell over discharged
            gpio_set_level(GPIO_IO_OUTPUT1, HIGH);
    }
    else if(HiCellVoltcount > 0)// any cell over discharged
    {
        gpio_set_level(GPIO_IO_OUTPUT1, HIGH);
    }
    /*
    if(cellData->cell_active_failure_cntr > 0)
    {
        g_cell_timeout_Cntr++;
    }
    */
    if(g_cell_timeout_Cntr > 0)//if there is any cell no response then shut off the switch
    {
        gpio_set_level(GPIO_IO_OUTPUT2, HIGH);
        gpio_set_level(GPIO_IO_OUTPUT1, HIGH);
    }
    if(param[0] == (CtrlMngrGetNumberCellsPaired()-1))
    {
        if(LowCellVoltcount == 0 && HiCellVoltcount == 0 && g_cell_timeout_Cntr == 0)//cellData->cell_active_failure_cntr == 0)
        {
            gpio_set_level(GPIO_IO_OUTPUT1, LOW);
            gpio_set_level(GPIO_IO_OUTPUT2, LOW);
        }
        LowCellVoltcount = 0;
        HiCellVoltcount = 0;
        g_cell_timeout_Cntr = 0;
    }
    /////////////////////////////
#endif

    if ( cellData->cell_sleep_request == true )
    {
        ESP_LOGD(PROCESS_COMMAND_TAG,"Cell id %d requesting to go to sleep",cellData->cellid);
        SendCellToSleep(cellData->cellid, cellData->cell_sleep_request);
    }

//    if ( cellData->cell_alarm_status == true && (!IS_ERR_CELL_LOOP_ENABLE()) )
//    if ( cellData->cell_alarm_status == true )
//    {
//        ERR_CELL_LOOP_ENABLE();
////        LED_ALARM_ON();
//    }

    ESP_LOGD(PROCESS_COMMAND_TAG, "Processing cell data: rpd %d %d %d %d %d %d %d %d %d",
        cellData->cellid,
        cellData->volt,
        cellData->ntc_res,
        cellData->ntc_res_external,
        cellData->resistance,
        cellData->current,
        cellData->cell_shunt_status,
        cellData->cell_alarm_status,
        cellData->cell_sleep_request );

    // State transition that we have received data from the cell module.
    // But if state is suspended, don't set back to GETCELLDATA_RECEIVED
    if (cell_data_get_status() == GETCELLDATA_WAITING_REQUEST){
        cell_data_app_send_message(GETCELLDATA_RECEIVED);
        ESP_LOGD(PROCESS_COMMAND_TAG, "cellData_app_send_message, GETCELLDATA_RECEIVED");

    } else {
        ESP_LOGW(PROCESS_COMMAND_TAG, "Get cell data is not in waiting request.");
    }

}

/*
 * Function     : CommandRequestParameter
 * Description  : Command for configuration, calibration and clearing calibration offset.
 *                RSP command.
 * Parameters   : controllerId: Not needed if rsp command from radio module.
 *                configType:
 *                param[0]
 *                param[1]
 *                cellId -> If cellId is supplied, then it is a process for calibration or clearing of calibration offset.
 *                          If cellId is not supplied, then it is a configuration process.
 * Returns      :
 */
static void CommandRequestParameter(void)
{
   int configtype, outString;
   int param[2];
   char *reqControllerId;
   char *controllerId="";
   int cellId;
   char *bpubuff;
   controllerId = CtrlMngrGetDeviceSrn();

   // When rsp comnmand receives from the BPU
   if (requestingProcess() == PROCESSTYPE_EXTERNAL || requestingProcess() == PROCESSTYPE_HTTPD) {
       if (!GetArg(&reqControllerId)){
           ESP_LOGW(PROCESS_COMMAND_TAG, "CommandRequestParameter,%s",MISSING_CONTROLLER_ID);
           return;
       }

       if (!checkControllerId(reqControllerId)){
           return;
       }
   }

   if ( !GetIntArg(&(configtype) ) || !GetIntArg(&(param[0])) || !GetIntArg(&(param[1]))) {
       ESP_LOGW(PROCESS_COMMAND_TAG, "CommandRequestParameter, Invalid parameters. configtype: %d, param[0]: %d, param[1]: %d",configtype, param[0], param[1]);
       return;
   }

   ESP_LOGI(PROCESS_COMMAND_TAG, "CommandRequestParameter, rsp command. Configtype: %d, param[0]: %d, param[1]: %d", configtype,param[0], param[1] );

   // Set the flag for Hardware configuration settings. If set to true, the controller module needs to reset after configurating cell modules.
   if (configtype >= BMS_CONTROL_CFG_POWERSUPPLY && configtype <= BMS_CONTROL_CFG_OUTPUT2_CONFIGTYPE){
       ESP_LOGW(PROCESS_COMMAND_TAG,"Received HW config updates");
       g_ConfigurationFlag |= CONFIG_HW_UPDATES;

   } else if (configtype >= BMS_CELL_CFG_SHUNTING_VOLT && configtype <= BMS_CELL_CFG_LINK_IDLE){
       ESP_LOGW(PROCESS_COMMAND_TAG,"Received cell config updates");
       g_ConfigurationFlag |= CONFIG_CELL_UPDATES;
   }

   // Update the configuration parameter
   if ( !CtrlMngrUpdateConfigParam(configtype, param) ){
      ESP_LOGE(PROCESS_COMMAND_TAG, "Failed to save config parameter [%d] to flash memory. Check param value.",configtype);

      if (requestingProcess() == PROCESSTYPE_EXTERNAL || requestingProcess() == PROCESSTYPE_HTTPD) {
        outString = asprintf(&bpubuff,"{\"status\":\"err\",\"controller_id\":\"%s\",\"msg\":\"%d\"}",controllerId, configtype);
        g_http_command_result = convert_to_json_format(false, "configtype");
        UartTransmitMessage((uint8_t *)bpubuff, outString,  UART_NUM_EXTERNAL);
        free(bpubuff);
      }
      return;
   }

   if (requestingProcess() == PROCESSTYPE_EXTERNAL){
       outString = asprintf(&bpubuff,"{\"status\":\"ok\",\"controller_id\":\"%s\",\"msg\":\"%d\"}",controllerId, configtype);
       UartTransmitMessage((uint8_t *)bpubuff, outString,  UART_NUM_EXTERNAL);
       free(bpubuff);

   }else if (requestingProcess() == PROCESSTYPE_HTTPD){
       g_http_command_result = convert_to_json_format_config_type(true,configtype);
   }


   if (configtype == BMS_CONFIG_END){ // Bpu to send the BMS_CONFIG_END to notify controller module to start configuring the cell modules.
       // Start sending rsp command to the cell modules. Sending of rsp command to cell modules will be handled by different task.
       ESP_LOGW(PROCESS_COMMAND_TAG,"Received config end.");
       g_ConfigurationFlag |= CONFIG_COMPLETE;

   // Cell calibration process.
   } else if (configtype == BMS_CELL_CFG_CALIB_CELL_VOLT || configtype == BMS_CELL_CFG_CALIB_CELL_TEMP ||
           configtype == BMS_CELL_CFG_CALIB_CELL_RESISTANCE || configtype == BMS_CELL_CFG_CALIB_CELL_CURRENT ||
           configtype == BMS_CELL_CFG_CELL_POST_RESISTANCE || configtype == BMS_CELL_CFG_CELL_INITIAL_RESISTANCE ||
           configtype == BMS_CELL_CFG_CALIB_RESET){

       if (!GetIntArg(&(cellId))){
           ESP_LOGE(PROCESS_COMMAND_TAG,"Missing cell Id in the parameter");
           return;
       }
       cell_data_suspend_task();

       if (configtype == BMS_CELL_CFG_CALIB_CELL_CURRENT){
           CommandAdcGetCurrentBaseline();

       } else if (configtype == BMS_CELL_CFG_CALIB_RESET) {
           uint16_t data_value[2];
           data_value[0] = cellId;
           data_value[1] = param[0];
           uart_transmit_message("ccl", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
           ESP_LOGW(PROCESS_COMMAND_TAG,"Sending command to cell module. ccl %d %d",cellId, param[0]);
           vTaskDelay(200/portTICK_PERIOD_MS);

       } else {
           uint16_t data_value[3];
           data_value[0] = cellId;
           data_value[1] = configtype;
           data_value[2] = param[0];
           uart_transmit_message("cal", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
           ESP_LOGW(PROCESS_COMMAND_TAG,"Sending command to cell module. cal %d %d %d",data_value[0], data_value[1],data_value[2]);
           vTaskDelay(200/portTICK_PERIOD_MS);
       }
       cell_data_resume_task();
   } else {
       //do nothing
       ESP_LOGI(PROCESS_COMMAND_TAG, "Config type: %d", configtype);
   }
}


/*
 * Function     : CommandRequestParameterResp
 * Description  : This function handles the response from the cell module returning a rrp command.
 * Parameters   :
 * Returns      :
 */
static void CommandRequestParameterResp(void)
{
    int param[3];

    if (!GetIntArg(&param[0]) || !GetIntArg(&param[1]) || !GetIntArg(&param[2])){
        ESP_LOGE(PROCESS_COMMAND_TAG,"CommandRequestParameterResp: %s",INVALID_PARAMETER);
        return;
    }

    if (checksum_receive(param, sizeof(param)/sizeof(param[0])) == CHECKSUM_ERROR){
        return;
    }

    if (param[1] == 1){
        ESP_LOGI(PROCESS_COMMAND_TAG,"Configuration of cell id: %d successful.",param[0]);
    }else{
        ESP_LOGE(PROCESS_COMMAND_TAG,"Configuration of cell id: %d not successful.",param[0]);
    }
}

/*
 * Function     : CommandUpdateConfig
 * Description  : Handles the xrp command from the bpu.
 *                Saves the controller configuration to the flash memory.
 *                Send configuration update to the connected cell modules.
 * Parameters   : Controller Id
 *                Config Type
 *                param0
 *                param1
 *                cellId: If cell Id is provided, then it is a process for calibration.
 * Returns      : None
 */
//TODO: xrp was consolidated to rsp command. This can be deleted. 01-11-2023
static void CommandUpdateConfig(void)
{
    int configtype, outString;
    int param[2];
    char xbuffer[CELLBUFFERTRANSMITSIZE];
    char *bpubuff;
    char *reqControllerId;
    char *controllerId;
    int cellId;


    controllerId = CtrlMngrGetDeviceSrn();
    memset(xbuffer,0,sizeof(xbuffer));

    if ( !GetArg(&reqControllerId) || !GetIntArg(&(configtype) ) || !GetIntArg(&(param[0])) || !GetIntArg(&(param[1]))) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandUpdateConfig, Invalid parameters. reqControllerId: %s, configtype: %d, param[0]: %d, param[1]: %d",
                reqControllerId, configtype, param[0], param[1]);
        return;
    }

    if (!checkControllerId(reqControllerId)){
        return;
    }

    ESP_LOGI(PROCESS_COMMAND_TAG, "CommandUpdateConfig, xrp command. Configtype: %d, param[0]: %d, param[1]: %d", configtype,param[0], param[1] );

    // Set the flag for Hardware configuration settings. If set to true, the controller module needs to reset after configurating cell modules.
    if (configtype >= BMS_CONTROL_CFG_POWERSUPPLY && configtype <= BMS_CONTROL_CFG_OUTPUT2_CONFIGTYPE){
        ESP_LOGW(PROCESS_COMMAND_TAG,"Received HW config updates");
        g_ConfigurationFlag |= CONFIG_HW_UPDATES;

    } else if (configtype >= BMS_CELL_CFG_SHUNTING_VOLT && configtype <= BMS_CELL_CFG_LINK_IDLE){
        ESP_LOGW(PROCESS_COMMAND_TAG,"Received cell config updates");
        g_ConfigurationFlag |= CONFIG_CELL_UPDATES;
    }

    // Update the configuration parameter
    if ( !CtrlMngrUpdateConfigParam(configtype, param) )
    {
       ESP_LOGE(PROCESS_COMMAND_TAG, "Failed to save config parameter [%d] to flash memory. Check param value.",configtype);
       outString = asprintf(&bpubuff,"{\"status\":\"err\",\"controller_id\":\"%s\",\"msg\":\"%d\"}",controllerId, configtype);
       g_http_command_result = convert_to_json_format(false, "configtype");
       UartTransmitMessage((uint8_t *)bpubuff, outString,  UART_NUM_EXTERNAL);
       free(bpubuff);
       return;
    }

    outString = asprintf(&bpubuff,"{\"status\":\"ok\",\"controller_id\":\"%s\",\"msg\":\"%d\"}",controllerId, configtype);

    if (requestingProcess() == PROCESSTYPE_EXTERNAL){
        UartTransmitMessage((uint8_t *)bpubuff, outString,  UART_NUM_EXTERNAL);

    }else if (requestingProcess() == PROCESSTYPE_HTTPD){
        g_http_command_result = convert_to_json_format_config_type(true,configtype);
    }

    if (configtype == BMS_CONFIG_END){ // Bpu to send the BMS_CONFIG_END to notify controller module to start configuring the cell modules.
        // Start sending rsp command to the cell modules. Sending of rsp command to cell modules will be handled by different task.
        ESP_LOGW(PROCESS_COMMAND_TAG,"Received config end.");
        g_ConfigurationFlag |= CONFIG_COMPLETE;

    // Cell calibration process.
    } else if (configtype == BMS_CELL_CFG_CALIB_CELL_VOLT || configtype == BMS_CELL_CFG_CALIB_CELL_TEMP ||
            configtype == BMS_CELL_CFG_CALIB_CELL_RESISTANCE || configtype == BMS_CELL_CFG_CALIB_CELL_CURRENT ||
            configtype == BMS_CELL_CFG_CELL_POST_RESISTANCE || configtype == BMS_CELL_CFG_CELL_INITIAL_RESISTANCE ||
            configtype == BMS_CELL_CFG_CALIB_RESET){

        if (!GetIntArg(&(cellId))){
            ESP_LOGW(PROCESS_COMMAND_TAG,"Missing cell Id in the parameter");
            return;
        }
        cell_data_suspend_task();

        if (configtype == BMS_CELL_CFG_CALIB_CELL_CURRENT){
            CommandAdcGetCurrentBaseline();

        } else if (configtype == BMS_CELL_CFG_CALIB_RESET) {
            uint16_t data_value[2];
            data_value[0] = cellId;
            data_value[1] = param[0];
            uart_transmit_message("ccl", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
            vTaskDelay(200/portTICK_PERIOD_MS);

        } else {
            uint16_t data_value[3];
            data_value[0] = cellId;
            data_value[1] = configtype;
            data_value[2] = param[0];
            uart_transmit_message("cal", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
            vTaskDelay(200/portTICK_PERIOD_MS);
        }
        cell_data_resume_task();
    } else {
        //do nothing
        ESP_LOGW(PROCESS_COMMAND_TAG, "Config type: %d", configtype);
    }

    free(bpubuff);

}

/*
 * Function     : CommandStartPair
 * Description  : Command to initiate pairing between bpu and controllers.
 * Parameters   : None: Pairing of controller module and cell modules
 *                param[0] : Any parameter will start radio, controller and cell module pairing.
 * Returns      : None
 */
void CommandStartPair(void)
{
    uint16_t outstring = 0;
    char *xbuffer = "";
    char *pst = "pst";
    int param[1] = {0};

    ESP_LOGI(PROCESS_COMMAND_TAG, "Start Pairing Process");

    if (requestingProcess() == PROCESSTYPE_EXTERNAL) {
        ESP_LOGW(PROCESS_COMMAND_TAG,"Pairing request from bpu serial line.");
        resume_external_pairing_task();
        g_external_pairing_signal_status |= EXTERNAL_PAIRING_CMD_RECEIVE;
        external_pairing_app_send_message(EXTERNAL_PAIRING_DETECTED);

    } else {

        cell_data_suspend_task();
        resume_pairing_task();
        vTaskDelay(500/portTICK_PERIOD_MS);

        g_http_command_result = convert_to_json_format(true,"Pairing Started");

        if ( GetIntArg(&(param[0]))){
            outstring = asprintf(&xbuffer,"%s",pst);
            UartTransmitMessage((uint8_t*)xbuffer, outstring,  UART_NUM_RADIO);
            free(xbuffer);
        }

        pairing_app_send_message( PAIRING_STARTED );
        SetBpuPairingState(BPU_PAIRING_STARTED);
    }
}

/*
 * Function     : CommandPairingRequest
 * Description  : Command from Cell modules.
 * Parameters   :
 * Returns      :
 */
static void CommandPairingRequest(void)
{
    pairing_app_message_e pairState = get_pairing_status();

    if ( pairState == PAIRING_WAITING_REQUEST ) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "Pairing request received from cell module");
        pairing_app_send_message( PAIRING_REQUESTED );
    } else {
        ESP_LOGE(PROCESS_COMMAND_TAG, "Pairing request not valid. Pairing state is: %d", pairState);
        return;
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
    ESP_LOGI(PROCESS_COMMAND_TAG, "CommandBroadCastPairReq. BPR command received.");
    // Check if the controller module is ready to accept bpr command from the bpu.
    if ( GetBpuPairingState() != BPU_PAIRING_WAITING_BROADCAST_REQUEST )
    {
        ESP_LOGW(PROCESS_COMMAND_TAG, "bpr command not acceptable. bpu pairing state: %d",GetBpuPairingState());
        return;
    }
    SetBpuPairingState(BPU_PAIRING_BROADCAST_REQUEST_RECEIVED);

}

/*
 * Function     : CommandBroadCastPairResp
 * Description  :
 * Parameters   :
 * Returns      :
 */
static void CommandBroadCastPairResp(void) //TODO: We don't need to to receive and process brp <cell id>, since we should be the one to send it.
{
    int numCells;

    if ( !GetIntArg(&(numCells)) ) {
        ESP_LOGE(PROCESS_COMMAND_TAG, "Invalid parameters");
        return;
    }

    SendBroadCastPairResp(numCells);
}

/*
 * Function     : CommandBroadCastPairingPaired
 * Description  : Handles the return message from the broadcast pairing response
 * Parameters   : None
 * Returns      : None
 */
static void CommandBroadCastPairingPaired(void)
{
    ESP_LOGI(PROCESS_COMMAND_TAG, "CommandBroadCastPairingPaired. BPP command received.");
    // Check if the controller module is ready to accept bpr command from the bpu.
    if ( GetBpuPairingState() != BPU_PAIRING_BROADCAST_WAITING_PAIRING_PAIRED )
    {
        ESP_LOGW(PROCESS_COMMAND_TAG, "bpr command not acceptable. bpu pairing state: %d",GetBpuPairingState());
        return;
    }

    SetBpuPairingState(BPU_PAIRING_COMPLETED);

}

/*
 * Function     : CommandReqTotalCells
 * Description  : A command to request the total number of cells connected to this controller.
 * Parameters   : param1: Control module serial ID (or MAC address)
 * Returns      : Returns the total number of cells.
 */
static void CommandReqTotalCells(void)
{
    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandReqTotalCells.");

    char *xbuffer;
    int outString;
    char *argString;
    char *controlId;
    controlId = CtrlMngrGetDeviceSrn();

    if ( !GetArg(&argString) ) {
        ESP_LOGE(PROCESS_COMMAND_TAG,"CommandReqTotalCells. GetArg() Error");
        return;
    }

    ESP_LOGI(PROCESS_COMMAND_TAG,"Device serial number in argString: %s",argString);
    ESP_LOGI(PROCESS_COMMAND_TAG,"Device serial number by macAddress: %s",controlId);

    if (!checkControllerId(argString)){
        return;
    }

    ESP_LOGI(PROCESS_COMMAND_TAG,"Device serial number: %s",controlId);

    outString = asprintf(&xbuffer,"{\"status\":\"ok\",\"controller_id\":\"%s\",\"number_of_cells\":\"%d\"}",
                          controlId,
                          CtrlMngrGetNumberCellsPaired());

    UartTransmitMessage((uint8_t *)xbuffer, outString,  UART_NUM_EXTERNAL);

    free(xbuffer);

}


/*
 * Function     : CommandExternalDevReqData
 * Description  : Requesting all cell data from a control module.
 *              : Origin of request can be from, External device (either RS-232 or RS-485).
 *              : For http server request, use rcd command.
 * Parameters   : param1: Control module serial ID (or MAC address)
 *                param2: bpu status
 *                param3: from cell id to retrieve
 *                param4: to cell id to retrieve.
 *                NOTE: if param3 and param4 is not present, then we retrieve all cell modules.
 * Returns      : Returns cell data in json format.
 */
static void CommandExternalDevReqData(void)
{
    char *reqControllerId;
    int bpuStatus;

    cell_data_t *cellData;
    char *deviceControlId;
    deviceControlId = CtrlMngrGetDeviceSrn();
    int rssi = 0; // For serial communication, rssi level is set to 0.
    cJSON *root, *data, *cell;
    int fromCellId, toCellId;

    if (get_pairing_status()!=PAIRING_DISABLE){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Controller is currently in pairing state. Retrieval of cell data not permitted." );
        return;
    }

    if ( !GetArg(&reqControllerId) ) {
        ESP_LOGW(PROCESS_COMMAND_TAG,"CommandExternalDevReqData. Invalid parameter.");
        return;
    }

    if (!checkControllerId(reqControllerId)){
        return;
    }

#ifdef DUMMY_CELL_DATA_TEST
    dummy_populating_cells(0);
#endif

    if ( !GetIntArg(&(bpuStatus))){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Invalid parameter. No Bpu Status");
    }

    if ( !GetIntArg(&(fromCellId)) || !GetIntArg(&(toCellId))) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "Retrieving all cell modules in this controller.");
        fromCellId = 1;
        toCellId = CtrlMngrGetNumberCellsPaired();
    } else {
        if (fromCellId > toCellId){
            ESP_LOGW(PROCESS_COMMAND_TAG, "toCellId should be greater than fromCellId. fromCellId: %d, toCellId: %d",fromCellId,toCellId );
            return;
        }

        if (fromCellId == 0){
            ESP_LOGW(PROCESS_COMMAND_TAG, "fromCellId should not be zero.");
            return;
        }

        if (toCellId > CtrlMngrGetNumberCellsPaired()){
            ESP_LOGW(PROCESS_COMMAND_TAG, "toCellId is greater than the total number of cells connected to this controller.");
            return;
        }
    }

    ESP_LOGD(PROCESS_COMMAND_TAG,"External device retrieving cell data from %d to %d.", fromCellId,toCellId );

    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "controller_id", cJSON_CreateString(deviceControlId));
    cJSON_AddItemToObject(root, "results", data = cJSON_CreateArray());

    for (int x = fromCellId; x <= toCellId; x++){

        cellData = CtrlMngrGetCellData2(x);

        cJSON_AddItemToArray(data, cell = cJSON_CreateObject());

        cJSON_AddItemToObject(cell, "cell_id", cJSON_CreateNumber(cellData->cellid));
        cJSON_AddItemToObject(cell, "status", cJSON_CreateString((cellData->status) ? OK_STRING : ERR_STRING));
        cJSON_AddItemToObject(cell, "cell", cJSON_CreateNumber(cellData->volt));
        cJSON_AddItemToObject(cell, "resistance", cJSON_CreateNumber(cellData->resistance));
        cJSON_AddItemToObject(cell, "current", cJSON_CreateNumber(cellData->current));
        cJSON_AddItemToObject(cell, "ntc_res", cJSON_CreateNumber(cellData->ntc_res));
        cJSON_AddItemToObject(cell, "ntc_res_ext", cJSON_CreateNumber(cellData->ntc_res_external));
        cJSON_AddItemToObject(cell, "shunt", cJSON_CreateString((cellData->cell_shunt_status) ? "Enabled" : "Disabled"));
        cJSON_AddItemToObject(cell, "cell_loop", cJSON_CreateString((cellData->cell_alarm_status) ? "Disabled" : "Enabled"));
        cJSON_AddItemToObject(cell, "rssi", cJSON_CreateNumber(rssi));
        // Update bpu status.
        cellData->bpu_status = bpuStatus;
    }

    if (s_command_result_buffer != NULL){
        cJSON_free(s_command_result_buffer);
    }

    s_command_result_buffer= cJSON_PrintUnformatted(root);

    ESP_LOGI(PROCESS_COMMAND_TAG,"s_command_result_buffer strlen: %d",strlen(s_command_result_buffer));

    if (strlen(s_command_result_buffer) == -1) {
        ESP_LOGE(PROCESS_COMMAND_TAG,"Invalid data. Not allowed to be sent out in the UART TX.");

    } else {

        if (requestingProcess() == PROCESSTYPE_EXTERNAL){
            ESP_LOGD(PROCESS_COMMAND_TAG,"Transmitting cell data back to external device");
            UartTransmitMessage((uint8_t *)s_command_result_buffer, strlen(s_command_result_buffer), UART_NUM_EXTERNAL);
            ESP_LOGI(PROCESS_COMMAND_TAG,"Transmission complete.");

        }else if (requestingProcess() == PROCESSTYPE_HTTPD){
            g_http_command_result = s_command_result_buffer;
        }
    }

    cJSON_Delete(root);
}

/*
 * Function     : CommandExternalDevUpdateShunt
 * Description  : Command to update shunt status
 * Parameters   :
 * Returns      :
 */
static void CommandExternalDevUpdateShunt(void){
    char *reqControllerId;
    int shuntStatus;
    int clustter1;
    int clustter2;
    int clustter3;
    int clustter4;
    cell_data_t *cellData;
    char *message;

    if ( !GetArg(&reqControllerId) ) {
        ESP_LOGW(PROCESS_COMMAND_TAG,"CommandExternalDevUpdateShunt. controller id.");
        return;
    }

    if (!checkControllerId(reqControllerId)){
        return;
    }

    if ( !GetIntArg(&(clustter3)) || !GetIntArg(&(clustter2)) || !GetIntArg(&(clustter1)) || !GetIntArg(&(clustter4))){
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandExternalDevUpdateShunt. Invalid parameter.");
        return;
    }

    ESP_LOGI(PROCESS_COMMAND_TAG,"CommandExternalDevUpdateShunt");
    reset_timer_control_shunt();

    for (int cellId = 1; cellId <= CtrlMngrGetNumberCellsPaired(); cellId++){
        cellData = CtrlMngrGetCellData2(cellId);

        if (cellId <= 16){
            shuntStatus = (clustter1 >> (cellId-1)) & 1;
            cellData->control_shunt = shuntStatus;
            ESP_LOGD(PROCESS_COMMAND_TAG,"cellId: %d, shunt status: %d",cellId,shuntStatus);

        } else if (cellId > 16 && cellId <= 32){
            shuntStatus = (clustter2 >> (cellId - 17)) & 1;
            cellData->control_shunt = shuntStatus;
            ESP_LOGD(PROCESS_COMMAND_TAG,"cellId: %d, shunt status: %d",cellId,shuntStatus);

        } else if (cellId > 32 && cellId <= 48){
            shuntStatus = (clustter3 >> (cellId - 33)) & 1;
            cellData->control_shunt = shuntStatus;
            ESP_LOGD(PROCESS_COMMAND_TAG,"cellId: %d, shunt status: %d",cellId,shuntStatus);
        } 
          else if (cellId > 48 && cellId <= 64){
            shuntStatus = (clustter4 >> (cellId - 49)) & 1;
            cellData->control_shunt = shuntStatus;
            ESP_LOGD(PROCESS_COMMAND_TAG,"cellId: %d, shunt status: %d",cellId,shuntStatus);
        } 
        else {
            ESP_LOGE(PROCESS_COMMAND_TAG,"Invalid cell id: %d", cellId);
            return;
        }
    }

    message = convert_to_json_format(true, "update shunt");

    if (requestingProcess() == PROCESSTYPE_EXTERNAL){
      UartTransmitMessage((uint8_t*)message, strlen(message), UART_NUM_EXTERNAL);
    }else if (requestingProcess() == PROCESSTYPE_HTTPD){
        g_http_command_result = message;
    }
}

/*
 * Function     : CommandExternalDevPairAck
 * Description  : Command to acknowledge pairing req
 * Parameters   :
 * Returns      :
 */
static void CommandExternalDevPairAck(void){

    char *reqControllerId;
    char *xbuffer;
    int outString;
    cJSON *root;
    char *out;

    if ( !GetArg(&reqControllerId) ) {
        ESP_LOGW(PROCESS_COMMAND_TAG,"CommandExternalDevPairAck. Missing controller id.");
        return;
    }

    ESP_LOGW(PROCESS_COMMAND_TAG,"Device serial number %s acknowledged by the external device.",reqControllerId);

    if (!checkControllerId(reqControllerId)){
        return;
    }

    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "status", cJSON_CreateString(OK_STRING));
    cJSON_AddItemToObject(root, "msg", cJSON_CreateString(PAIR_SUCCESS));
    cJSON_AddItemToObject(root, "controller_id", cJSON_CreateString(reqControllerId));

    out = cJSON_PrintUnformatted(root);
    outString = asprintf(&xbuffer,"%s",out);
    UartTransmitMessage((uint8_t *)xbuffer, outString,  UART_NUM_EXTERNAL);

//    SetExtDevPairingStatus(EXT_DEVICE_PAIRING_ACK);
    external_pairing_app_send_message(EXTERNAL_PAIRING_ACK);
    cJSON_free(out);
    cJSON_Delete(root);
    free(xbuffer);

}

/*
 * Function     : CommandExternalDevPair
 * Description  : Notify the system that bpu has sent a pairing request to controller modules.
 *                At this state, controller id is still unknown to bpu.
 * Parameters   :
 * Returns      :
 */
//TODO: xpr command was consolidated with pst command. This can be deleted. 01-11-2023
static void CommandExternalDevPair(void){
    ESP_LOGW(PROCESS_COMMAND_TAG,"CommandExternalDevPair");
    resume_external_pairing_task();
    g_external_pairing_signal_status |= EXTERNAL_PAIRING_CMD_RECEIVE;
//    SetExtDevPairingStatus(EXT_DEVICE_PAIRING_DETECTED);
    external_pairing_app_send_message(EXTERNAL_PAIRING_DETECTED);
}

/*
 * Function     : CommandChangeCellId
 * Description  : Update cell id.
 *                IMPORTANT: This command should not be called
 *                during NORMAL OPERATION
 * Parameters   :
 * Returns      :
 */
//static void CommandChangeCellId(void)
//{
//    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandChangeCellId");
//    int currentCellId;
//    int newCellId;
//    char xbuffer[CELLBUFFERTRANSMITSIZE];
//    char *reqControllerId;
//
//    if ( !GetArg(&reqControllerId)){
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Missing controller id.");
//        return;
//    }
//
//    if (!checkControllerId(reqControllerId)){
//       return;
//    }
//
//    if ( !GetIntArg(&(currentCellId) ) || !GetIntArg(&(newCellId)) ) {
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Invalid parameters");
//        return;
//    }
//
//    memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);
//    snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "ecc %d %d", currentCellId, newCellId);
//
//    UartTransmitMessage((uint8_t*)xbuffer, CELLBUFFERTRANSMITSIZE,  UART_NUM_CELL_MODULES);
//
//}

/*
 * Function     : CommandChangeTotalCellsPaired
 * Description  : Update the total cells paired in the control module
 *                IMPORTANT: This command should not be called
 *                during NORMAL OPERATION
 * Parameters   :
 * Returns      :
 */
static void CommandChangeTotalCellsPaired()
{
    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandChangeTotalCellsPaired");
    int newTotalPairedCells;
    char *reqControllerId;

    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Missing controller id.");
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    if ( !GetIntArg(&(newTotalPairedCells)) ) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "Invalid parameters");
        return;
    }

//    CtrlMngrWriteToFlash(NVM_TOTAL_CELLSPAIRED, newTotalPairedCells );
    if (FlashWrite(m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED], newTotalPairedCells)){
        g_http_command_result = convert_to_json_format(true, "Successful.");
    }else{
        g_http_command_result = convert_to_json_format(false, "Unsuccessful.");
    }


}

/*
 * Function     : CommandReadFlash
 * Description  : Reads the flash memory of esp32
 * Parameters   : None
 * Returns      : None
 */
static void CommandDumpFlashMemory(void)
{
    uint16_t value;
    uint16_t nvm[NVM_TOTAL_KEY];
    char *xbuffer;
    char *temp = "Current value in flash memory. \n\r";
    char *reqControllerId;

    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Missing controller id.");
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    for (int i = 0; i < NVM_TOTAL_KEY; i++)
    {
        if (!FlashRead(m_NVM_KeyString[i], &value))
        {
            ESP_LOGE(PROCESS_COMMAND_TAG, "Failure to read in flash memory. m_NVM_KeyString: %s",m_NVM_KeyString[i]);
            asprintf(&xbuffer, "Failure to read in flash memory. m_NVM_KeyString: %s",m_NVM_KeyString[i]);
            g_http_command_result = convert_to_json_format(true, xbuffer);
            free(xbuffer);
            return;
        }
        nvm[i] = value;
    }

    for (int i = 0; i < NVM_TOTAL_KEY; i++)
    {
        asprintf(&xbuffer,"%s -> %d \r",m_NVM_KeyString[i],nvm[i]);
        strcat(temp,xbuffer);
        free(xbuffer);
    }

    asprintf(&xbuffer, "%s",temp);
    g_http_command_result = convert_to_json_format(true, xbuffer);
    free(xbuffer);

}

/*
 * Function     : CommandEraseCellModuleFlash
 * Description  : Erase the flash memory of the cell modules
 * Parameters   : param0, controller id
 *              : param1, cell id
 * Returns      : None
 */
//static void CommandEraseCellModuleFlash(void)
//{
//    int cellId;
//    char xbuffer[CELLBUFFERTRANSMITSIZE];
//    char *reqControllerId;
//
//    if ( !GetArg(&reqControllerId)){
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Missing controller id.");
//        return;
//    }
//
//    if (!checkControllerId(reqControllerId)){
//       return;
//    }
//
//
//    if ( !GetIntArg(&(cellId)) ) {
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Invalid parameters");
//        return;
//    }
//
//    ESP_LOGW(PROCESS_COMMAND_TAG, "Erasing data in the cell module's flash memory");
//
//    memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);
//    snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "eef %d", cellId);
//
//    UartTransmitMessage((uint8_t*)xbuffer, CELLBUFFERTRANSMITSIZE,  UART_NUM_CELL_MODULES);
//
//}

/*
 * Function     : CommandSuspendResumeCellData
 * Description  : Suspends fetching of cell data OR
 *                Resumes fetching of cell data.
 * Parameters   : param0 (reqControllerId) - controller id
 *                param1: 0 to resume OR 1 to suspend OR 2 status
 * Returns      : None
 */
static void CommandSuspendResumeCellData(void)
{
    int param[1];
    char *reqControllerId;
    char *msg;

    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, MISSING_CONTROLLER_ID);
        g_http_command_result = convert_to_json_format(false, MISSING_CONTROLLER_ID);
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    if ( !GetIntArg(&(param[0])) ) {
        ESP_LOGW(PROCESS_COMMAND_TAG, INVALID_PARAMETER);
        g_http_command_result = convert_to_json_format(false, INVALID_PARAMETER);
        return;
    }

    switch (param[0])
    {
        case 0:
            msg = "Resume retrieval of data from control module to cell modules.";
            ESP_LOGW(PROCESS_COMMAND_TAG, "%s",msg);
            cell_data_resume_task();
            g_http_command_result = convert_to_json_format(true, msg);
            break;
        case 1:
            msg = "Suspend retrieval of data from control module to cell modules.";
            ESP_LOGW(PROCESS_COMMAND_TAG, "%s",msg);
            cell_data_suspend_task();
            g_http_command_result = convert_to_json_format(true, msg);
            break;
        case 2:
        default:
            asprintf(&msg,"cell data status: %d",cell_data_get_status());
            ESP_LOGW(PROCESS_COMMAND_TAG, "%s",msg);
            g_http_command_result = convert_to_json_format(true, msg);
            free(msg);
            break;
    }
}

/*
 * Function     : CommandGetCellResRef
 * Description  : Command to cell module to capture cell
 *                resistance reference
 * Parameters   : None
 * Returns      : None
 */
//static void CommandGetCellResRef(void)
//{
//    int cellId;
//    char xbuffer[CELLBUFFERTRANSMITSIZE];
//    char *reqControllerId;
//
//    if ( !GetArg(&reqControllerId)){
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Missing controller id.");
//        return;
//    }
//
//    if (!checkControllerId(reqControllerId)){
//       return;
//    }
//
//
//    if ( !GetIntArg(&(cellId)) ) {
//        ESP_LOGW(PROCESS_COMMAND_TAG, "Invalid parameters");
//        return;
//    }
//
//    ESP_LOGW(PROCESS_COMMAND_TAG, "Cell resistance calibration at cell id: %d",cellId);
//
//    memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);
//    snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "egf %d", cellId);
//
//    UartTransmitMessage((uint8_t*)xbuffer, CELLBUFFERTRANSMITSIZE,  UART_NUM_CELL_MODULES);
//
//}

static void CommandSleepRadioChip(void)
{
    char *xbuffer;
    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandSleepRadioChip");
    char *msg = "Put the msp430 chip to sleep";
    asprintf(&xbuffer, "%s\n\r",msg);
    g_http_command_result = convert_to_json_format(true, xbuffer);

    char *rsl = "rsl";
    UartTransmitMessage((uint8_t*)rsl, 5,  UART_NUM_RADIO);

    free(xbuffer);
}

/*
 * Function     : commandCalibrateAdc
 * Description  : Command to perform calibration and retrieval of calibration offset values.
 * Parameters   : controller id
 *                cellId: Cell Id Note: if 0, then send the command to all cell modules connected to this controller.
 *                                      if NULL, reads the offset value.
 *                type: 38 - voltage
 *                      39 - temperature
 *                      40 - resistance
 *                      41 - current
 *                      0  - request a calibration offset values.
 *                value: reference value for calibration(if there's any)
 * Returns      :
 */
static void CommandCalibrateAdc(void)
{
    int cellId;
    int configType;
    int value;
    char xbuffer[CELLBUFFERTRANSMITSIZE];
    char *reqControllerId;
    uint16_t data_value[3];
    cell_data_t *cell_data;


    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, "%s",MISSING_CONTROLLER_ID);
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    if ( !GetIntArg(&(cellId))){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Retrieving offset values.");
        vTaskDelay(200/portTICK_PERIOD_MS);
        g_http_command_result = displayOffSetValues();
        return;
    }

    if ( !GetIntArg(&(configType)) || !GetIntArg(&(value))) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "%s",MISSING_PARAMETER);
        return;
    }

    // Stops retrieving of cell data from cell modules
    cell_data_suspend_task();
    vTaskDelay(2000/portTICK_PERIOD_MS);

    memset(xbuffer, 0, CELLBUFFERTRANSMITSIZE);

    if(configType == 0){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Requesting offset values from cells.");
        for (int y = 1; y <= CtrlMngrGetNumberCellsPaired(); y++)
        {
            ESP_LOGW(PROCESS_COMMAND_TAG, "Request calibration offset from cell id: %d",y);
            snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"cal %d 0 0", y );
            data_value[0] = y;
            data_value[1] = 0;
            data_value[2] = 0;
            uart_transmit_message("cal", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
            vTaskDelay(CAL_DELAY/portTICK_PERIOD_MS);
        }

        g_http_command_result = convert_to_json_format(true, xbuffer);
        cell_data_resume_task();
        return;
    }

    if (cellId != CELLID_ZERO){
        snprintf( xbuffer, CELLBUFFERTRANSMITSIZE, "cal %d %d %d", cellId, configType, value);
        data_value[0] = cellId;
        data_value[1] = configType;
        data_value[2] = value;
        uart_transmit_message("cal", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
        g_http_command_result = convert_to_json_format(true, xbuffer);

    }else{

        for (int y = 1; y <= CtrlMngrGetNumberCellsPaired(); y++)
        {
            ESP_LOGI(PROCESS_COMMAND_TAG, "Calibrating cell id: %d",y);
            snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"cal %d %d %d", y, configType, value );

            data_value[0] = y;
            data_value[1] = configType;

            if (configType == BMS_CELL_CFG_CELL_POST_RESISTANCE || configType == BMS_CELL_CFG_CELL_INITIAL_RESISTANCE){
                cell_data = CtrlMngrGetCellData2(y);
                value = cell_data->resistance;
                ESP_LOGW(PROCESS_COMMAND_TAG, "Updating resistance at configType: %d, cell id: %d with resistance of: %d",configType, y, value);
            }

            data_value[2] = value;
            uart_transmit_message("cal", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
            vTaskDelay(CAL_DELAY/portTICK_PERIOD_MS);
        }
        g_http_command_result = convert_to_json_format(true, "Calibrating all cell modules");

    }

    vTaskDelay(3000/portTICK_PERIOD_MS);
    cell_data_resume_task();
}

/*
 * Function     : CommandCalibrateResp
 * Description  : Command to handle the calibration response from cell modules
 * Parameters   : param[0]: cell id
 *                param[1]: configType - Configuration type.
 *                param[2]: Reset value.
 *
 * Returns      :
 */
static void CommandCalibrateResp(void)
{
    int param[4];
    cell_data_t *cellData;


    if (!GetIntArg(&(param[0])) || !GetIntArg(&(param[1])) || !GetIntArg(&(param[2])) || !GetIntArg(&(param[3])))
    {
        ESP_LOGE(PROCESS_COMMAND_TAG, "CommandCalibrateResp, %s",MISSING_PARAMETER);
        return;
    }

    if (checksum_receive(param, sizeof(param)/sizeof(param[0])) == CHECKSUM_ERROR){
        return;
    }

    cellData = CtrlMngrGetCellData2(param[0]);

    ESP_LOGW(PROCESS_COMMAND_TAG,"Received calibrate response. CellId: %d with configtype: %d had and offset value of: %d",cellData->cellid,param[1], param[2]);

    switch (param[1])
    {
        case BMS_CELL_CFG_CALIB_CELL_VOLT:
            cellData->voltage_offset = param[2];
            break;
        case BMS_CELL_CFG_CALIB_CELL_TEMP:
            cellData->temperature_offSet = param[2];
            break;
        case BMS_CELL_CFG_CALIB_CELL_RESISTANCE:
            cellData->resistance_offSet = param[2];
            break;
        case BMS_CELL_CFG_CELL_POST_RESISTANCE:
            cellData->post_resistance = param[2];
            break;
        case BMS_CELL_CFG_CELL_INITIAL_RESISTANCE:
            cellData->initial_resistance = param[2];
            break;
        default:
            ESP_LOGE(PROCESS_COMMAND_TAG,"%s. configType: %d",INVALID_PARAMETER,param[1]);
            break;
    }

    //Resumes the retrieving of cell data after receiving response from the calibration.
//    cell_data_resume_task();
}

/*
 * Function     : CommandGetCalibrateDataResp
 * Description  : Command that receives the calibration offset from the cell modules.
 * Parameters   : CellId
 *                volt Offset
 *                Resistance Offset
 *                Temperature Offset
 *
 * Returns      :
 */
static void CommandGetCalibrateDataResp(void)
{
    cell_data_t *cell_data;
    int param[7];

    //cell_id, voltage_offset, resistance_offset, temperature_offset, post resistance, initial resistance, checksum error.
    for (int x=0; x < 7; x++) {
        if (!GetIntArg(&(param[x]))) {
            ESP_LOGE(PROCESS_COMMAND_TAG, "CommandGetCalibrateDataResp, %s, param[%d]",MISSING_PARAMETER,x);
            return;
        }
    }

    if (checksum_receive(param, sizeof(param)/sizeof(param[0])) == CHECKSUM_ERROR){
        return;
    }

    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandGetCalibrateDataResp");
    cell_data = CtrlMngrGetCellData2(param[0]);
    cell_data->voltage_offset = param[1];
    cell_data->resistance_offSet = param[2];
    cell_data->temperature_offSet = param[3];
    cell_data->post_resistance = param[4];
    cell_data->initial_resistance = param[5];

}



/*
 * Function     : commandResetOffset
 * Description  : Command to reset all or specific offset.
 * Parameters   : controller Id
 *                cellId: Cell Id OR 0 to reset offset for all cell modules.
 *                type: 38 - voltage
 *                      39 - temperature
 *                      40 - resistance
 *                      0  - clear all config type offset.
 * Returns      :
 */
static void CommandResetOffset(void)
{
    int cellId;
    int configType;
    char *reqControllerId;
    uint16_t data_value[2];

    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandResetOffset");

    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, "%s",MISSING_CONTROLLER_ID);
        g_http_command_result = convert_to_json_format(false, "reset calibration");
        return;
    }

    if (!checkControllerId(reqControllerId)){
       g_http_command_result = convert_to_json_format(false, "reset calibration");
       return;
    }

    if ( !GetIntArg(&cellId) || !GetIntArg(&configType)){
        ESP_LOGW(PROCESS_COMMAND_TAG, "%s",MISSING_PARAMETER);
        g_http_command_result = convert_to_json_format(false, "reset calibration");
        return;
    }

    // Stops retrieving of cell data from cell modules
    cell_data_suspend_task();
    vTaskDelay(2000/portTICK_PERIOD_MS);

    if (cellId!=0){
        data_value[0] = cellId;
        data_value[1] = configType;

        uart_transmit_message("ccl", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

        g_http_command_result = convert_to_json_format(true, "reset calibration");

    }else{
        for (int y = 1; y <= CtrlMngrGetNumberCellsPaired(); y++)
        {
            data_value[0] = y;
            data_value[1] = configType;
            uart_transmit_message("ccl", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);
            vTaskDelay(CAL_DELAY/portTICK_PERIOD_MS);
        }
        g_http_command_result = convert_to_json_format(true, "Clearing all offset");
    }

    if (requestingProcess() == PROCESSTYPE_EXTERNAL){
      UartTransmitMessage((uint8_t*)g_http_command_result, strlen(g_http_command_result), UART_NUM_EXTERNAL);
    }
    //Resumes the retrieval of cell data
    vTaskDelay(3000/portTICK_PERIOD_MS);
    cell_data_resume_task();
}

/*
 * Function     : CommandAcknowledge
 * Description  : Common command to handle an acknowledgement command from the cell modules.
 * Parameters   : Command requested
 *                cellId: Cell Id
 *                status: 1 -> ok
 *                        0 -> not ok
 * Returns      :
 */
static void CommandAcknowledge(void)
{
    char *command;
    int param[3];

    if (!GetArg(&command) || !GetIntArg(&param[0]) || !GetIntArg(&param[1]) || !GetIntArg(&param[2])){
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandAcknowledge. %s", INVALID_PARAMETER);
        return;
    }

    if (checksum_receive(param, sizeof(param)/sizeof(param[0])) == CHECKSUM_ERROR){
        return;
    }

    if (param[1]){
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandAcknowledge. command: %s, Cell id: %d, status: %s",command, param[0], OK_STRING );
    }else{
        ESP_LOGE(PROCESS_COMMAND_TAG, "CommandAcknowledge. command: %s, Cell id: %d, status: %s",command, param[0], ERR_STRING );
    }
}

static void CommandUnknown(void)
{
    ESP_LOGW(PROCESS_COMMAND_TAG, "Received UNK command");
    //do not process anything
    return;
}

static void CommandNull(void)//char *str)
{
    //ESP_LOGW(PROCESS_COMMAND_TAG, "Received invalid command  -> %s", str);
    ESP_LOGW(PROCESS_COMMAND_TAG, "Received invalid command");
    return;
}


static void CommandFlashWrite(void)
{
    char *address;
    char *data;
    int outstring;
    char xbuffer[CELLBUFFERTRANSMITSIZE];
    char *reqControllerId;

    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Missing controller id.");
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    //CellData_t cellData;
    if ( !GetArg(&(address)) || !GetArg(&(data)) ) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandAddress parameter missing");
        return;
    }
    char *msg = "flw";

    outstring = snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"%s %s %s",msg, address, data );

    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandFlashWrite: %s",xbuffer);
    UartTransmitMessage((uint8_t*)xbuffer, outstring,  UART_NUM_RADIO);

//    memset(m_CommandResult, NULL, 150);
    char *response = "Writing to radio flash memory successful.";
    g_http_command_result = convert_to_json_format(true, response);
}

static void CommandFlashRead(void)
{
    char *msg = "flr";
    char *address;
    int outstring;
    char *xbuffer;
    char *reqControllerId;

    if ( !GetArg(&reqControllerId)){
        ESP_LOGW(PROCESS_COMMAND_TAG, "Missing controller id.");
        return;
    }

    if (!checkControllerId(reqControllerId)){
       return;
    }

    if ( !GetArg(&(address)) ) {
        ESP_LOGW(PROCESS_COMMAND_TAG, "CommandAddress parameter missing");
        return;
    }
    outstring = asprintf(&xbuffer,"%s %s", msg, address );

    ESP_LOGW(PROCESS_COMMAND_TAG, "CommandFlashRead: %s",xbuffer);
    UartTransmitMessage((uint8_t*)xbuffer, outstring,  UART_NUM_RADIO);

    char *response = "Send cmd to read radio flash.";
    g_http_command_result = convert_to_json_format(true, response);;

    free(xbuffer);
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
void ProcessCommandLine(char* commandLine)
{
  unsigned i;
  char str[4] = { 0, 0, 0, 0 };

  ESP_LOGD(PROCESS_COMMAND_TAG, "ProcessCommandLine: %s", commandLine);
  mCommandLineArguments = 0;
  char *ptr = commandLine;
  while((ptr = strchr(ptr, ' ')) != NULL) {
      mCommandLineArguments++;
      ptr++;
  }
  ESP_LOGD(PROCESS_COMMAND_TAG, "ProcessCommandLine: %d arguments", mCommandLineArguments);
  for (i = 0; commandTable[i].commandCharacter != 0; i++)
  {
  	memcpy(str, commandLine, 3);
    //if (mCommandLine[0] == commandTable[i].commandCharacter)
  	if(strcmp(str, commandTable[i].commandCharacter) == 0)
    {
      resetParsing(commandLine);
      SkipField();  // Skip over command
//      mCommandTableIndex = i;
      (commandTable[i].handler)();
      return;
    }
  }
  CommandNull();//commandLine);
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
    ProcessCommandLine(mCommandLine);
    mCommandLineIndex = 0;
    break;

  case '\b':
    if (mCommandLineIndex != 0) {
      mCommandLineIndex--;
      mCommandLine[mCommandLineIndex] = 0; // Ensure command line is terminated
    }
    break;

  default:
//	ESP_LOGD(PROCESS_COMMAND_TAG, "default cmdline: %s", mCommandLine);
    if (mCommandLineIndex < COMMAND_LENGTH) {
        mCommandLine[mCommandLineIndex++] = c;
        mCommandLine[mCommandLineIndex] = 0; // Ensure command line is terminated
    }
    break;
  }
}

/*
 * Function     : CommandCharacter
 * Description  :
 * Parameters   :
 * Returns      :
 */
void CommandCharacterCell(uint8_t c)
{
  switch(c)
  {
  case '\n':
    break;

  case '\r':
    mCommandLineCell[mCommandLineCellIndex] = 0; // Ensure command line is terminated
    ProcessCommandLine(mCommandLineCell);
    mCommandLineCellIndex = 0;
    break;

  case '\b':
    if (mCommandLineCellIndex != 0) {
        mCommandLineCellIndex--;
        mCommandLineCell[mCommandLineCellIndex] = 0; // Ensure command line is terminated
    }
    break;

  default:
//  ESP_LOGD(PROCESS_COMMAND_TAG, "default cmdline: %s", mCommandLine);
    if (mCommandLineCellIndex < COMMAND_LENGTH) {
        mCommandLineCell[mCommandLineCellIndex++] = c;
        mCommandLineCell[mCommandLineCellIndex] = 0; // Ensure command line is terminated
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
	esp_log_level_set(PROCESS_COMMAND_TAG, ESP_LOG_INFO);
	ESP_LOGI(PROCESS_COMMAND_TAG, "ProcessCommandInit()" );
//	mCommandTableIndex =0;
	mCommandLineIndex = 0;
	mParsePointer = NULL;
	g_ConfigurationFlag = CONFIG_NO_UPDATES;
	g_HwConfigChangeFromPrevious = false;

	ESP_ERROR_CHECK(esp_timer_create(&external_device_command_time_out_args, &s_external_device_command_time_out_hanlder));
	ESP_ERROR_CHECK(esp_timer_start_once(s_external_device_command_time_out_hanlder, EXTERNAL_CMD_TIMEOUT));

}



void ProcessCommandConfigure(){

    char xbuffer[CELLBUFFERTRANSMITSIZE];
    cell_configuration_parameter_t *configParam;
    uint16_t data_value[4];

    if (g_ConfigurationFlag == CONFIG_NO_UPDATES){
        return;
    }

    if ((g_ConfigurationFlag & CONFIG_COMPLETE) == CONFIG_COMPLETE){
        ESP_LOGW(PROCESS_COMMAND_TAG,"Configuration complete. mConfigurationFlag: %d",g_ConfigurationFlag);

        if ((g_ConfigurationFlag & CONFIG_CELL_UPDATES) == CONFIG_CELL_UPDATES){
            ESP_LOGW(PROCESS_COMMAND_TAG,"Start configuring cell modules.");
            cell_data_suspend_task();
            configParam = CtrlMngrGetConfigParam();
            vTaskDelay(100/portTICK_PERIOD_MS);

            for (int y = 1; y <= CtrlMngrGetNumberCellsPaired(); y++){

                ESP_LOGI(PROCESS_COMMAND_TAG, "Updating cell modules configuration parameters.");

                data_value[0] = y;

                data_value[1] = BMS_CELL_CFG_SHUNTING_VOLT;
                data_value[2] = configParam->max_shunting_cell_voltage;
                data_value[3] = configParam->min_shunting_cell_voltage;
                uart_transmit_message("rsp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

                snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"rsp %d %d %d %d", y, BMS_CELL_CFG_SHUNTING_VOLT, configParam->max_shunting_cell_voltage, configParam->min_shunting_cell_voltage );
                ESP_LOGI(PROCESS_COMMAND_TAG, "%s",xbuffer);
                vTaskDelay(RSP_DELAY/portTICK_PERIOD_MS);

                data_value[1] = BMS_CELL_CFG_CRITICAL_VOLT;
                data_value[2] = configParam->max_critical_cell_voltage_threshold;
                data_value[3] = configParam->min_critical_cell_voltage_threshold;
                uart_transmit_message("rsp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

                snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"rsp %d %d %d %d", y, BMS_CELL_CFG_CRITICAL_VOLT, configParam->max_critical_cell_voltage_threshold, configParam->min_critical_cell_voltage_threshold );
                ESP_LOGI(PROCESS_COMMAND_TAG, "%s",xbuffer);
                vTaskDelay(RSP_DELAY/portTICK_PERIOD_MS);

                data_value[1] = BMS_CELL_CFG_NTC_RES;
                data_value[2] = configParam->max_ntc_resistance;
                data_value[3] = configParam->min_ntc_resistance;
                uart_transmit_message("rsp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

                snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"rsp %d %d %d %d", y, BMS_CELL_CFG_NTC_RES, configParam->max_ntc_resistance, configParam->min_ntc_resistance);
                ESP_LOGI(PROCESS_COMMAND_TAG, "%s",xbuffer);
                vTaskDelay(RSP_DELAY/portTICK_PERIOD_MS);

                data_value[1] = BMS_CELL_CFG_SHNT_RTC;
                data_value[2] = configParam->max_shunt_ntc;
                data_value[3] = configParam->min_shunt_ntc;
                uart_transmit_message("rsp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

                snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"rsp %d %d %d %d", y, BMS_CELL_CFG_SHNT_RTC, configParam->max_shunt_ntc, configParam->min_shunt_ntc);
                ESP_LOGI(PROCESS_COMMAND_TAG, "%s",xbuffer);
                vTaskDelay(RSP_DELAY/portTICK_PERIOD_MS);

                data_value[1] = BMS_CELL_CFG_CELL_RES;
                data_value[2] = configParam->max_cell_resistance;
                data_value[3] = 0;
                uart_transmit_message("rsp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

                snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"rsp %d %d %d %d", y, BMS_CELL_CFG_CELL_RES, configParam->max_cell_resistance, 0);
                ESP_LOGI(PROCESS_COMMAND_TAG, "%s",xbuffer);
                vTaskDelay(RSP_DELAY/portTICK_PERIOD_MS);

                data_value[1] = BMS_CELL_CFG_VOLT_HYST;
                data_value[2] = configParam->cell_volt_hyst;
                data_value[3] = configParam->cell_volt_hyst;
                uart_transmit_message("rsp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

                snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"rsp %d %d %d %d", y, BMS_CELL_CFG_VOLT_HYST, configParam->cell_volt_hyst, configParam->cell_volt_hyst);
                ESP_LOGI(PROCESS_COMMAND_TAG, "%s",xbuffer);
                vTaskDelay(RSP_DELAY/portTICK_PERIOD_MS);

                data_value[1] = BMS_CELL_CFG_NTC_HYST;
                data_value[2] = configParam->ntc_resistance_hyst;
                data_value[3] = configParam->ntc_resistance_hyst;
                uart_transmit_message("rsp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

                snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"rsp %d %d %d %d", y, BMS_CELL_CFG_NTC_HYST, configParam->ntc_resistance_hyst, configParam->ntc_resistance_hyst);
                ESP_LOGI(PROCESS_COMMAND_TAG, "%s",xbuffer);
                vTaskDelay(RSP_DELAY/portTICK_PERIOD_MS);

                data_value[1] = BMS_CELL_CFG_LOW_BATT;
                data_value[2] = configParam->sleep_voltage_threshold;
                data_value[3] = configParam->sleep_voltage_threshold;
                uart_transmit_message("rsp", data_value, sizeof(data_value)/sizeof(data_value[0]), UART_NUM_CELL);

                snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"rsp %d %d %d %d", y, BMS_CELL_CFG_LOW_BATT, configParam->sleep_voltage_threshold, configParam->sleep_voltage_threshold);
                ESP_LOGI(PROCESS_COMMAND_TAG, "%s",xbuffer);
                vTaskDelay(RSP_DELAY/portTICK_PERIOD_MS);

            }

            ESP_LOGI(PROCESS_COMMAND_TAG,"Configuring cell modules completed.");
            vTaskDelay(1000/portTICK_PERIOD_MS);
            cell_data_resume_task();
        }

        if ((g_ConfigurationFlag & CONFIG_HW_UPDATES) == CONFIG_HW_UPDATES){
            if (g_HwConfigChangeFromPrevious) {
                ESP_LOGW(PROCESS_COMMAND_TAG, "Hardware configuration has been updated. Restarting controller module.");
                CtrlMngrRestartController();
            }
        }

        // Resets the flag to no configuration updates.
        g_ConfigurationFlag = CONFIG_NO_UPDATES;

    }
}
/*
 * Time out call back when no xus command received from the external / http OR
 * no upd command received from radio module.
 */
void external_device_command_time_out_callback(void *arg)
{
    // Ensure that shunting will be off when no xus command is received from the external device.
    ESP_LOGD(PROCESS_COMMAND_TAG,"No updates for control shunt for some time now. Forced shunting to be off for all cell modules");

    cell_data_t *cell_data;
    for (int id = 1; id <= CtrlMngrGetNumberCellsPaired(); id++){
        cell_data = CtrlMngrGetCellData2(id);
        cell_data->control_shunt = false;
    }

    ESP_ERROR_CHECK(esp_timer_start_once(s_external_device_command_time_out_hanlder, EXTERNAL_CMD_TIMEOUT));
    get_controller_system_fault(SYSTEMFAULT_BPU_COMMUNICATION_STATUS)->status = FAIL;

}
