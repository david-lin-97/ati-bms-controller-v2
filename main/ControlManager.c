/*
 * ControlManager.c
 *
 *  Created on: 2 Mar 2022
 *      Author: Marc.Lozarita
 */


#include <stdio.h>
#include <stdlib.h>

#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_wifi.h"

#include "ControlManager.h"
#include "Http.h"
#include "Adc.h"
#include <cJSON.h>
#include <Wifi.h>
//#include "esp_system.h"
//#include "esp_app_format.h"
#include "esp_ota_ops.h"


#define WAKEUPTIMERINSEC            10
#define WAKEUPTIMER                 WAKEUPTIMERINSEC*1000000 //microseconds


static ControlStatus_t m_ControlStatus;
static ControllerDeviceInfo_t m_device;
static CellData_t m_CellData[REGRISTERED_CELLS_MAX];
static CellConfigParam_t m_configParam;
static uint8_t m_deviceSerialNumFlag;
static bool m_GetAllCellDataFlag;
static int m_FromCellId;
static int m_toCellId;


//static CheckCellData_e m_CheckCellData;
static uint32_t m_totalCellsPaired;              // The total number or paired cells in the bms control module
static char *m_firmwareVer = "0.0.0.1";
static const char *CONTROL_MANAGER_TAG = "CONTROL_MANAGER";
/*
 * Function     : sendControlModToSleep
 * Description  : Puts the control module to deep sleep
 * Parameters   : None
 * Returns      : None
 */
static void sendControlModToSleep()
{
    for (int x = 3; x>0; x--)
    {
        ESP_LOGW(CONTROL_MANAGER_TAG,"Control module sleeping in %d", x );
        vTaskDelay(1000/portTICK_PERIOD_MS);
    }

//    CtrlMngrWriteToFlash(NVM_CONTROL_MOD_SLEEP_STATUS, 1);
    FlashWrite(m_NVM_KeyString[NVM_CONTROL_MOD_SLEEP_STATUS], 1);

    ESP_ERROR_CHECK(esp_wifi_stop());
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(WAKEUPTIMER));
    esp_default_wake_deep_sleep();
    esp_deep_sleep_start();
}

static bool sendRadioChipToSleep()
{
    int outString;
    char *xbuffer;

    outString = asprintf(&xbuffer,"rsl \n\r" );
    ESP_LOGI(CONTROL_MANAGER_TAG, "sendRadioChipToSleep: %s", xbuffer);

    if ( !UartTransmitMessage((uint8_t *)xbuffer, outString, UART_NUM_RADIO_CHIP) ){
        return false;
    }
    return true;
}

static void resetCellId(uint8_t cellId){

    char xbuffer[CELLBUFFERTRANSMITSIZE];
    ESP_LOGW(CONTROL_MANAGER_TAG, "CellId %d not responding. Cell will be automatically reset", cellId);
    snprintf(xbuffer, CELLBUFFERTRANSMITSIZE,"rst %d\n\r", cellId );
    UartTransmitMessage((uint8_t *)&xbuffer, CELLBUFFERTRANSMITSIZE, UART_NUM_CELL_MODULES);
}

static void setRadioConfigAddress()
{
    int conveyor = 0;
    int position = 1;
    int frame = 0;
    int outstring;
    char *xbuffer;

    // Setting radio rf address
    outstring = asprintf(&xbuffer, "adr %d %d %d\n\r",conveyor, position, frame );
    UartTransmitMessage((uint8_t*)xbuffer, outstring, UART_NUM_RADIO_CHIP);
}


/*
 * Function     : SetCellModulesToSleep
 * Description  : Send all the cell modules to sleep when control module is powered by the battery.
 *                In addition, put control module to sleep.
 * Parameters   : None
 * Returns      : None
 */
void SetCellModulesToSleep()
{
    ESP_LOGW(CONTROL_MANAGER_TAG,"Putting all the cell modules and the control module to sleep.");

    // if the control module is powered by the battery, and one cell module requesting for a sleep, then control module
    // to put all cell modules to sleep.
    if ( (m_device.powerSupply == POWER_SUPPLY_BATTERY_CONNECTED) )
    {
        for ( int x =1; x <= m_totalCellsPaired; x++ )
        {
            if ( m_CellData[x].cellSleepStatus == false )
            {
                SendCellToSleep(x, true);
            }
        }
//        sendRadioChipToSleep();
//        vTaskDelay(10000/portTICK_PERIOD_MS);
        sendControlModToSleep();
    }
}

/*
 * Function     : CtrlMngrAnalysedSleepStatus
 * Description  : Checks for how many cell modules are awake. If more than half is still sleeping,
 *              : put the control module back to sleep, otherwise control module proceed as normal.
 * Parameters   :
 * Returns      :
 */
void CtrlMngrAnalysedCellMod()
{
    ESP_LOGD(CONTROL_MANAGER_TAG,"m_ControlStatus.control_sleep_status: %d",m_ControlStatus.control_sleep_status);

    int cellFailCntr=0;
    int cellAlarmCtr=0;


    for ( int x =1; x <= m_totalCellsPaired; x++ )
    {
        // Check if cell is still in sleeping mode by counting the failure response from the upd command.
        if ( m_CellData[x].cellActiveFailureCntr > 0 ){
            cellFailCntr++;
        }

        if ( m_CellData[x].cellAlarmStatus == true ){
            cellAlarmCtr++;
        }

        // Cell not responding for the upd commands. try to reset the cell id.
        if ( m_CellData[x].cellActiveFailureCntr > MAX_CELLFAILURE_COUNT_RESET ){
            resetCellId(x);
            // Reset the failure counter to MAX_FAILURE_COUNT. This will tag that no cell data will be
            //transmitted to bpu
            m_CellData[x].cellActiveFailureCntr = MAX_FAILURE_COUNT;
        }

    }

    if ( (m_device.powerSupply == POWER_SUPPLY_BATTERY_CONNECTED) && (m_ControlStatus.control_sleep_status == true) )
    {
        // If the number of cells that are not responding is greater than half the number of total paired cells, then
        // put the control module to sleep.
        if ( cellFailCntr > ( m_totalCellsPaired / 2 ) ){
            ESP_LOGW(CONTROL_MANAGER_TAG,"Wake up cells not enough. Control module back to sleep. cellFailCntr: %d", cellFailCntr);
            sendControlModToSleep();
        }else{
            ESP_LOGW(CONTROL_MANAGER_TAG,"Control module should be awake from now on....");
            m_ControlStatus.control_sleep_status= false;
            FlashWrite(m_NVM_KeyString[NVM_CONTROL_MOD_SLEEP_STATUS], 0);
        }
    }

    // To clear out the ERR_CELL_LOOP and RED LED
    if ( cellAlarmCtr == 0 && ( IS_ERR_CELL_LOOP_ENABLE() || !IS_LED_RED_OFF()) )
    {
        ERR_CELL_LOOP_DISABLE();
        LED_RED_OFF();
    }
    //Note: Enabling the error cell loop will be done instantly when control module receives an alarm
    // status in the process command rpd.

}



/*
 * Function     : getMacAddress
 * Description  : Gets the device mac address and store it to pMacAddress
 * Parameters   : None
 * Returns      : None
 */
static void getMacAddress()
{
    uint8_t mac[6];
    char *pMacAddress;

    ESP_ERROR_CHECK(esp_efuse_mac_get_default(mac));
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA ));

    asprintf(&pMacAddress,"%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5] );
    ESP_LOGI(CONTROL_MANAGER_TAG, "Mac Address: %s", pMacAddress);
    m_device.controlSerialNumber = pMacAddress;

}

/*
 * Function     : loadFlashMemory
 * Description  : Retrieves data from the flash memory.
 * Parameters   : None
 * Returns      : None
 */
static void loadFlashMemory()
{
    uint16_t value;
    uint16_t temp[NVM_TOTAL_KEY];

    for (int i = 0; i < NVM_TOTAL_KEY; i++)
    {
        temp[i] = FlashRead(m_NVM_KeyString[i], &value) ? value: 0xff;
        ESP_LOGI(CONTROL_MANAGER_TAG,"%s : %d",m_NVM_KeyString[i], temp[i]);
    }

    m_totalCellsPaired                    = temp[NVM_TOTAL_CELLSPAIRED];
    m_deviceSerialNumFlag                 = temp[NVM_DEVICE_SERIAL_NUMBER_FLAG];

    m_configParam.maxCellVoltage          = temp[NVM_CELL_VOLT_MAX];
    m_configParam.minCellVoltage          = temp[NVM_CELL_VOLT_MIN];
    m_configParam.maxCellBalanceThreshold = temp[NVM_CELL_BALANCE_THRESHOLD_MAX];
    m_configParam.minCellBalanceThreshold = temp[NVM_CELL_BALANCE_THRESHOLD_MIN];
    m_configParam.maxNtcRes               = temp[NVM_CELL_NTC_RES_MAX];
    m_configParam.minNtcRes               = temp[NVM_CELL_NTC_RES_MIN];
    m_configParam.maxShuntNtc             = temp[NVM_SHUNT_NTC_MAX];
    m_configParam.minShuntNtc             = temp[NVM_SHUNT_NTC_MIN];
    m_configParam.maxCellRes              = temp[NVM_CELL_HIGH_RESISTANCE];
    m_configParam.cellVoltHyst            = temp[NVM_CELL_VOLT_HYST];
    m_configParam.NtcResHyst              = temp[NVM_CELL_NTC_RES_HYST];
    m_configParam.sleepVoltageThreshold   = temp[NVM_CELL_SLEEP_VOLTAGE_THRESH];

    m_device.currentBaseline              = temp[NVM_ADC_BASELINE];
    m_device.currentSensorType            = temp[NVM_ADC_CURRENTSENSORTYPE];
    m_device.powerSupply                  = temp[NVM_POWERSUPPLY];
    m_ControlStatus.control_sleep_status  = temp[NVM_CONTROL_MOD_SLEEP_STATUS];
    m_device.serialType                   = temp[NVM_EXTERNAL_DEVICE_SERIAL_TYPE];
    m_device.rs485TerminatorEnable        = temp[NVM_RS485_TERMINATOR_ENABLE];
    m_device.in1Config                    = temp[NVM_IO_INPUT1_CONFIG];
    m_device.out1Config                   = temp[NVM_IO_OUTPUT1_CONFIG];
    m_device.out2Config                   = temp[NVM_IO_OUTPUT2_CONFIG];
    SetStaticIpFlag(temp[NVM_STATIC_IP_SETTING_FLAG]);

}

/*
 * Function     :CtrlMngrInit
 * Description  :Initialise the control manager file
 * Parameters   :
 * Returns      :
 */
void CtrlMngrInit(){
    esp_log_level_set(CONTROL_MANAGER_TAG, ESP_LOG_INFO);
    ESP_LOGI(CONTROL_MANAGER_TAG,"Start of CtrlMngrInit");

    GpioInit();
    loadFlashMemory();
    AdcCalibrationInit();

    getMacAddress();
    uartDeviceInit();
    ProcessCommandInit();
    CellDataProcessInit();
    PairingInit();
    ExternalPairingProcessInit();
    BpuPairingProcessInit();
    m_GetAllCellDataFlag = false;





    if ( m_totalCellsPaired == 0xff || m_totalCellsPaired > REGRISTERED_CELLS_MAX){
        ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid total number of paired cells. m_totalCellsPaired: %d", m_totalCellsPaired);
        ESP_LOGW(CONTROL_MANAGER_TAG, "Setting m_totalCellsPaired to 1");
        m_totalCellsPaired = 1;
    }
    ESP_LOGI(CONTROL_MANAGER_TAG,"Total cells paired to this control is: %d", m_totalCellsPaired);

    CtrlMngrUpdateCellObjects();

//    ESP_LOGI(CONTROL_MANAGER_TAG,"Device Serial number: %s", m_device.controlSerialNumber);
    m_device.maximumAllowedPairedCells = REGRISTERED_CELLS_MAX;

    // Default if not set to flash memory
    if (m_ControlStatus.control_sleep_status == 0xff){
        m_ControlStatus.control_sleep_status = false;
    }
    if (m_device.powerSupply == 0xff){
        m_device.powerSupply = POWER_SUPPLY_BPU;
    }
    if (m_device.serialType == 0xff){
        m_device.serialType = SERIAL_RS232;
        m_device.rs485TerminatorEnable = false;
    }
    if (m_device.rs485TerminatorEnable == 0xff){
        m_device.rs485TerminatorEnable = false;
    }
    if (m_device.currentSensorType == 0xff){
        m_device.currentSensorType = CURRENT_TYPE_200_AMP;
    }

    char *nfo = "nfo\r\n";
    UartTransmitMessage((uint8_t*)nfo, strlen(nfo),  UART_NUM_RADIO_CHIP);

    if (m_deviceSerialNumFlag == 0xff){
        ESP_LOGW(CONTROL_MANAGER_TAG, "Set RFID Address of %s to msp430 chip.", m_device.controlSerialNumber);
        //Send srn command to msp430 chip to set the
        CommandRadioSetRfidAdr();
        setRadioConfigAddress();
    }

    const esp_app_desc_t *ver;
    ver = esp_ota_get_app_description();

    ESP_LOGI(CONTROL_MANAGER_TAG, "Firmware version: %s, Compile Date: %s, Time: %s",ver->version, ver->date, ver->time);

}
/*
 * Function     : CtrlMngrGetDeviceSrn
 * Description  : Returns the control serial number
 * Parameters   :
 * Returns      : Returns the control serial number
 */
char *CtrlMngrGetDeviceSrn(){
    return m_device.controlSerialNumber;
}

/*
 * Function     : CtrlMngrGetConfigParam
 * Description  :
 * Parameters   :
 * Returns      : Returns the address of m_configParam
 */
CellConfigParam_t *CtrlMngrGetConfigParam()
{
    return &m_configParam;
}

/*
 * Function     :CtrlMngrUpdateCellObjects
 * Description  :Updates the cell objects
 * Parameters   :
 * Returns      :
 */
void CtrlMngrUpdateCellObjects(){

    if ( m_totalCellsPaired > 0){

        for (int x = 0; x < m_totalCellsPaired; x++){
            CtrlMngrSetCellid(x+1);                                //Assigning the cell id sequentially, starting from 1
        }

#ifdef FOR_TESTING
        MAC_TEST_DUMMY_CELL_DATA();
#endif

    }else{
       // do nothing and wait until the device will go to pairing mode.
    }

}


/*
 * Function     :CtrlMngrGetCellData
 * Description  :Cell data to be sent to the BPU controller via MSP 430 radio chip
 * Parameters   :
 * Returns      :
 */
CellData_t CtrlMngrGetCellData(uint8_t cellid){
    ESP_LOGD(CONTROL_MANAGER_TAG,"m_CellData[%d].cellid: %d", cellid, m_CellData[cellid].cellid );
    return m_CellData[cellid];
}

CellData_t *CtrlMngrGetCellData2(uint8_t cellid){
    return &m_CellData[cellid];
}


/*
 * Function     : CtrlMngrSetCellid
 * Description  : sets the cell id for the m_CellData array
 * Parameters   : cellid
 * Returns      : None
 */
void CtrlMngrSetCellid(int cellid){
    m_CellData[cellid].cellid = cellid;
}

/*
 * Function     : CtrlMngrSetNumberCellsPaired
 * Description  : stores the total number of cells paired in the controller
 * Parameters   : number of cells paired
 * Returns      : None
 */
void CtrlMngrSetNumberCellsPaired(uint8_t num)
{
    m_totalCellsPaired = num;
}

/*
 * Function     : CtrlMngrGetNumberCellsPaired
 * Description  : Retrieves the number of cell paired in the controller
 * Parameters   : None
 * Returns      : Number of cells paired in the controller
 */
uint8_t CtrlMngrGetNumberCellsPaired(){
    return m_totalCellsPaired;
}

/*
 * Function     :CtrlMngrUpdateConfigParam
 * Description  :
 * Parameters   :
 * Returns      :
 */
bool CtrlMngrUpdateConfigParam (int type, int *value)
{
    bool ret = true;

    switch(type)
    {

    case BMS_CELL_CFG_CELL_VOLT:
    {
        m_configParam.maxCellVoltage = value[0];
        m_configParam.minCellVoltage = value[1];
        FlashWrite(m_NVM_KeyString[NVM_CELL_VOLT_MAX],m_configParam.maxCellVoltage);
        FlashWrite(m_NVM_KeyString[NVM_CELL_VOLT_MIN],m_configParam.minCellVoltage);
        break;
    }
    case BMS_CELL_CFG_CRTL_VOLT:
    {
        m_configParam.maxCellBalanceThreshold = value[0];
        m_configParam.minCellBalanceThreshold = value[1];
        FlashWrite(m_NVM_KeyString[NVM_CELL_BALANCE_THRESHOLD_MAX],m_configParam.maxCellBalanceThreshold);
        FlashWrite(m_NVM_KeyString[NVM_CELL_BALANCE_THRESHOLD_MIN],m_configParam.minCellBalanceThreshold);
        break;
    }
    case BMS_CELL_CFG_NTC_RES:
    {
        m_configParam.maxNtcRes = value[0];
        m_configParam.minNtcRes = value[1];
        FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_MAX],m_configParam.maxNtcRes);
        FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_MIN],m_configParam.minNtcRes);
        break;
    }
    case BMS_CELL_CFG_SHNT_RTC:
    {
        m_configParam.maxShuntNtc = value[0];
        m_configParam.minShuntNtc = value[1];
        FlashWrite(m_NVM_KeyString[NVM_SHUNT_NTC_MAX],m_configParam.maxShuntNtc);
        FlashWrite(m_NVM_KeyString[NVM_SHUNT_NTC_MIN],m_configParam.minShuntNtc);
        break;
    }
    case BMS_CELL_CFG_CELL_RES:
    {
        m_configParam.maxCellRes = value[0];
        FlashWrite(m_NVM_KeyString[NVM_CELL_HIGH_RESISTANCE],m_configParam.maxCellRes);
        break;
    }
    case BMS_CELL_CFG_VOLT_HYST:
    {
        m_configParam.cellVoltHyst = value[0];
        FlashWrite(m_NVM_KeyString[NVM_CELL_VOLT_HYST],m_configParam.cellVoltHyst);
        break;
    }
    case BMS_CELL_CFG_NTC_HYST:
    {
        m_configParam.NtcResHyst = value[0];
        ret = FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_HYST],m_configParam.NtcResHyst) ? true : false;

        break;
    }
    case BMS_CELL_CFG_LOW_BATT:
    {
        m_configParam.sleepVoltageThreshold = value[0];
        ret = FlashWrite(m_NVM_KeyString[NVM_CELL_SLEEP_VOLTAGE_THRESH],m_configParam.sleepVoltageThreshold) ? true : false;
        break;
    }
    case BMS_CELL_CFG_LINK_IDLE:
        // nothing to do.... this is radio related stuff.
        break;

/*
 * Below are for the device related configurations
 */
    case BMS_CONTROL_CFG_POWERSUPPLY:
    {
    //POWER_SUPPLY_BATTERY_CONNECTED =0,
    //POWER_SUPPLY_EXTERNAL,
    //POWER_SUPPLY_BPU

        if ( value[0] == POWER_SUPPLY_BATTERY_CONNECTED || value[0] == POWER_SUPPLY_EXTERNAL || value[0] == POWER_SUPPLY_BPU) {
            if(m_device.powerSupply != value[0]){
                m_device.powerSupply = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_POWERSUPPLY], m_device.powerSupply) ? true : false;
            }

        }else{
            ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid value for power supply config, %d ",value[0] );
            ret = false;

        }
        break;
    }

    case BMS_CONTROL_CFG_EXTDEV_SERIAL_TYPE:
    {
    //SERIAL_RS232 =0,
    //SERIAL_RS485
        if ( value[0] == SERIAL_RS232 || value[0] == SERIAL_RS485 ) {
            if(m_device.serialType!=value[0]){
                m_device.serialType = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_EXTERNAL_DEVICE_SERIAL_TYPE], m_device.serialType) ? true : false;
            }
        }else{
            ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid value for external device serial type config, %d ",value[0] );
            ret = false;
        }

        break;
    }

    case BMS_CONTROL_CFG_TERM_ENABLE:
    {
        //RS485 either ENABLE OR DISABLE
        if ( value[0] == 0 || value[0] == 1 ) {
            if (m_device.rs485TerminatorEnable!= value[0]){
                m_device.rs485TerminatorEnable = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_RS485_TERMINATOR_ENABLE], m_device.rs485TerminatorEnable) ? true : false;
            }

        }else{
            ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid value for terminator enable conffig, %d ",value[0] );
            ret = false;
        }
        break;
    }

    case BMS_CONTROL_CFG_SENSORTYPE:
    {

        if ( value[0] == CURRENT_TYPE_200_AMP ||
             value[0] == CURRENT_TYPE_400_AMP ||
             value[0] == CURRENT_TYPE_100_AMP ||
             value[0] == CURRENT_TYPE_50_AMP ||
             value[0] == CURRENT_TYPE_25_AMP ){

            if (m_device.currentSensorType != value[0]){
                m_device.currentSensorType = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_ADC_CURRENTSENSORTYPE], m_device.currentSensorType) ? true : false;
            }
        }else{
            ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid value for current sensor type:, %d ",value[0] );
            ret = false;
        }
        break;
    }

    case BMS_CONTROL_CFG_INPUT1_CONFIGTYPE:
    {
        if ( value[0] == IO_INPUT_CONFIG1 || value[0] == IO_INPUT_CONFIG2 || value[0] == IO_INPUT_CONFIG3) {
            if (m_device.in1Config != value[0]){
                m_device.in1Config = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_IO_INPUT1_CONFIG], m_device.in1Config) ? true : false;
            }

        }else{
            ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid value for input1 config, %d ",value[0] );
            ret = false;
        }
        break;
    }

    case BMS_CONTROL_CFG_OUTPUT1_CONFIGTYPE:
    {
        if ( value[0] == IO_OUTPUT_CONFIG1 || value[0] == IO_OUTPUT_CONFIG2 || value[0] == IO_OUTPUT_CONFIG3) {
            if (m_device.out1Config != value[0]){
                m_device.out1Config = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_IO_OUTPUT1_CONFIG], m_device.out1Config) ? true : false;
            }

        }else{
            ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid value for output1 config, %d ",value[0] );
            ret = false;
        }
        break;
    }
    case BMS_CONTROL_CFG_OUTPUT2_CONFIGTYPE:
    {
        if ( value[0] == IO_OUTPUT_CONFIG1 || value[0] == IO_OUTPUT_CONFIG2 || value[0] == IO_OUTPUT_CONFIG3) {
            if (m_device.out2Config != value[0]){
                m_device.out2Config = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_IO_OUTPUT2_CONFIG], m_device.out2Config) ? true : false;
            }

        }else{
            ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid value for output2 config, %d ",value[0] );
            ret = false;
        }

        break;
    }

    case BMS_CONFIG_END:
        ESP_LOGI(CONTROL_MANAGER_TAG, "Controller configuration complete." );
        ret = true;
        break;

    default:
        ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid config type, %d ",type );
        ret = false;
    break;
    }

    return ret;

}

//void CtrlMngrWriteToFlash(NVM_KeyString_Index index, uint16_t val )
//{
//    m_NvmData[index] = val;
//    ESP_LOGI(CONTROL_MANAGER_TAG,"flash key string: %s, %d\n\r",m_NVM_KeyString[index],m_NvmData[index] );
//    FlashWrite( m_NVM_KeyString[index],m_NvmData[index] );
//}

/*
 * Function     :
 * Description  :
 * Parameters   :
 * Returns      :
 */
char *CtrlMngrGetFwVer() {
    return m_firmwareVer;
}

/*
 * Function     : CtrlMngrGetControlInfo
 * Description  : Gets the control device information
 * Parameters   : cellid
 * Returns      : None
 */
ControllerDeviceInfo_t CtrlMngrGetControlInfo(){
    return m_device;
}


void CtrlMngrSetFlagData(int fromCellId, int toCellId){
    m_GetAllCellDataFlag = true;
    m_FromCellId = fromCellId;
    m_toCellId = toCellId;
}

bool CtrlMngrGetFlagData(){

    return m_GetAllCellDataFlag;
}

void ExternalDeviceGetData(){

    CellData_t *cellData;
    int outString;
    char *xbuffer;
    char *control_id;
    control_id = CtrlMngrGetDeviceSrn();
    int rssi = 0; // For serial communication, rssi level is set to 0.
    char *status;
    cJSON *root, *data, *cell;
    char *out;

    root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "controller_id", cJSON_CreateString(control_id));
    cJSON_AddItemToObject(root, "results", data = cJSON_CreateArray());

    for (int x = m_FromCellId; x <= m_toCellId; x++){

        cellData = CtrlMngrGetCellData2(x);
        status = (cellData->status) ? "ok" : "err";

        cJSON_AddItemToArray(data, cell = cJSON_CreateObject());

        cJSON_AddItemToObject(cell, "cell_id", cJSON_CreateNumber(cellData->cellid));
        cJSON_AddItemToObject(cell, "status", cJSON_CreateString(status));
        cJSON_AddItemToObject(cell, "cell", cJSON_CreateNumber(cellData->volt));
        cJSON_AddItemToObject(cell, "resistance", cJSON_CreateNumber(cellData->resistance));
        cJSON_AddItemToObject(cell, "current", cJSON_CreateNumber(cellData->current));
        cJSON_AddItemToObject(cell, "ntc_res", cJSON_CreateNumber(cellData->ntcRes));
        cJSON_AddItemToObject(cell, "ntc_res_ext", cJSON_CreateNumber(cellData->NtcResistanceEXT));
        cJSON_AddItemToObject(cell, "shunt", cJSON_CreateString(cellData->shuntStatus ? "Enabled" : "Disabled"));
        cJSON_AddItemToObject(cell, "cell_loop", cJSON_CreateString(!cellData->cellAlarmStatus ? "Enabled" : "Disabled"));
        cJSON_AddItemToObject(cell, "rssi", cJSON_CreateNumber(rssi));

    }

    out = cJSON_PrintUnformatted(root);
    outString = asprintf(&xbuffer,"%s\r\n",out);

    ESP_LOGI(CONTROL_MANAGER_TAG,"Transmitting cell data back to external device");

    if (outString == -1) {
        ESP_LOGE(CONTROL_MANAGER_TAG,"Invalid data. Not allowed to be sent out in the UART TX.");
    } else {
        UartTransmitMessage((uint8_t *)xbuffer, outString, UART_NUM_EXTERNAL_DEVICE);
        ESP_LOGI(CONTROL_MANAGER_TAG,"Transmission complete.");
    }

    cJSON_Delete(root);

    free(out);
    free(xbuffer);

    m_GetAllCellDataFlag = false;

}

void CtrlMngrLoop()
{
    CellDataProcessLoop();
    PairingProcessOp();
    ExtDevPairingProcessOp();
    BpuPairingProcessOp();



}


