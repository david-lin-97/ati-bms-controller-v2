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
#include "CommonStrings.h"

#include <Wifi.h>
#include "esp_ota_ops.h"
#include "esp_mac.h"

#define WAKEUPTIMERINSEC            10
#define WAKEUPTIMER                 WAKEUPTIMERINSEC*1000000 //microseconds

static ControlStatus_t m_ControlStatus;
static ControllerDeviceInfo_t m_device;
static cell_data_t m_CellData[REGRISTERED_CELLS_MAX];
static cell_configuration_parameter_t m_configParam;
static uint8_t m_deviceSerialNumFlag;
static uint32_t m_totalCellsPaired;              // The total number or paired cells in the bms control module
static const char *CONTROL_MANAGER_TAG = "CONTROL_MANAGER";

static control_system_alarm_t m_control_system_alarm;
uint8_t g_GreenLedStatus;
system_fault_t m_controller_system_fault[SYSTEM_FAULT_MAX_INDEX];

extern bool g_HwConfigChangeFromPrevious;

#ifdef DUMMY_CELL_DATA_TEST
static uint8_t s_dummy_volt_counter = 0;
static uint16_t s_dummy_volt = 3200;
#endif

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

    outString = asprintf(&xbuffer,"rsl" );
    ESP_LOGI(CONTROL_MANAGER_TAG, "sendRadioChipToSleep: %s", xbuffer);

    if ( !UartTransmitMessage((uint8_t *)xbuffer, outString, UART_NUM_RADIO) ){
        return false;
    }
    free(xbuffer);
    return true;
}

static void setRadioConfigAddress()
{
    int conveyor = 0;
    int position = 1;
    int frame = 0;
    int outstring;
    char *xbuffer;

    // Setting radio rf address
    outstring = asprintf(&xbuffer, "adr %d %d %d",conveyor, position, frame );
    UartTransmitMessage((uint8_t*)xbuffer, outstring, UART_NUM_RADIO);
    free(xbuffer);
}

static void setRadioChannel()
{
    int channel = 1;
    int outstring;
    char *xbuffer;

    // Setting radio channel
    outstring = asprintf(&xbuffer, "chn %d 1",channel);
    UartTransmitMessage((uint8_t*)xbuffer, outstring, UART_NUM_RADIO);
    free(xbuffer);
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
    // if the control module is powered by the battery, and one cell module requesting for a sleep, then control module
    // to put all cell modules to sleep.
    if ( (m_device.powerSupply == POWER_SUPPLY_BATTERY) )
    {
        ESP_LOGW(CONTROL_MANAGER_TAG,"Putting all the cell modules and the control module to sleep.");
        for ( int x =1; x <= m_totalCellsPaired; x++ )
        {
            if ( m_CellData[x].cell_sleep_status == false )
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
//void CtrlMngrAnalysedCellMod()
//{
//    ESP_LOGD(CONTROL_MANAGER_TAG,"m_ControlStatus.control_sleep_status: %d",m_ControlStatus.control_sleep_status);
//
//    int cellFailCntr=0;
//    int cellAlarmCtr=0;
//
//
//    for ( int x =1; x <= m_totalCellsPaired; x++ )
//    {
//        // Check if cell is still in sleeping mode by counting the failure response from the upd command.
//        if ( m_CellData[x].cell_active_failure_cntr > 0 ){
//            cellFailCntr++;
//        }
//
//        if ( m_CellData[x].cell_alarm_status == true ){
//            cellAlarmCtr++;
//        }
//
//        // Cell not responding for the upd commands. try to reset the cell id.
//        if ( m_CellData[x].cell_active_failure_cntr > MAX_CELLFAILURE_COUNT_RESET ){
//            resetCellId(x);
//            // Reset the failure counter to MAX_FAILURE_COUNT. This will tag that no cell data will be transmitted to bpu.
//            m_CellData[x].cell_active_failure_cntr = MAX_FAILURE_COUNT;
//            vTaskDelay(5000/portTICK_PERIOD_MS);
//        }
//    }
//
//    if ( (m_device.powerSupply == POWER_SUPPLY_BATTERY) && (m_ControlStatus.control_sleep_status == true) )
//    {
//        // If the number of cells that are not responding is greater than half the number of total paired cells, then
//        // put the control module to sleep.
//        if ( cellFailCntr > ( m_totalCellsPaired / 2 ) ){
//            ESP_LOGW(CONTROL_MANAGER_TAG,"Wake up cells not enough. Control module back to sleep. cellFailCntr: %d", cellFailCntr);
//            sendControlModToSleep();
//        }else{
//            ESP_LOGW(CONTROL_MANAGER_TAG,"Control module should be awake from now on....");
//            m_ControlStatus.control_sleep_status= false;
//            FlashWrite(m_NVM_KeyString[NVM_CONTROL_MOD_SLEEP_STATUS], 0);
//        }
//    }
//
//    // To clear out the ERR_CELL_LOOP and RED LED
//    if ( cellAlarmCtr == 0 && ( IS_ERR_CELL_LOOP_ENABLE() || !IS_LED_ALARM_OFF()) ){
//        ERR_CELL_LOOP_DISABLE();
//        LED_ALARM_OFF();
//    }
//    //Note: Enabling the error cell loop will be done instantly when control module receives an alarm
//    // status in the process command rpd.
//
//    if ( cellAlarmCtr > 0 && IS_LED_ALARM_OFF()){
//        LED_ALARM_ON();
//    }
//}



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

    m_totalCellsPaired                                = temp[NVM_TOTAL_CELLSPAIRED];
    m_deviceSerialNumFlag                             = temp[NVM_DEVICE_SERIAL_NUMBER_FLAG];

    m_configParam.max_shunting_cell_voltage           = temp[NVM_SHUNTING_CELL_VOLT_MAX];
    m_configParam.min_shunting_cell_voltage           = temp[NVM_SHUNTING_CELL_VOLT_MIN];
    m_configParam.max_critical_cell_voltage_threshold = temp[NVM_CRITICAL_CELL_THRESHOLD_MAX];
    m_configParam.min_critical_cell_voltage_threshold = temp[NVM_CRITICAL_CELL_THRESHOLD_MIN];
    m_configParam.max_ntc_resistance                  = temp[NVM_CELL_NTC_RES_MAX];
    m_configParam.min_ntc_resistance                  = temp[NVM_CELL_NTC_RES_MIN];
    m_configParam.max_shunt_ntc                       = temp[NVM_SHUNT_NTC_MAX];
    m_configParam.min_shunt_ntc                       = temp[NVM_SHUNT_NTC_MIN];
    m_configParam.max_cell_resistance                 = temp[NVM_CELL_HIGH_RESISTANCE];
    m_configParam.cell_volt_hyst                      = temp[NVM_CELL_VOLT_HYST];
    m_configParam.ntc_resistance_hyst                 = temp[NVM_CELL_NTC_RES_HYST];
    m_configParam.sleep_voltage_threshold             = temp[NVM_CELL_SLEEP_VOLTAGE_THRESH];

    m_device.current_baseline_low                     = temp[NVM_ADC_BASELINE_LOW];
    m_device.current_baseline_high                    = temp[NVM_ADC_BASELINE_HIGH];
    m_device.currentSensorType                        = temp[NVM_ADC_CURRENTSENSORTYPE];
    m_device.powerSupply                              = temp[NVM_POWERSUPPLY];
    m_ControlStatus.control_sleep_status              = temp[NVM_CONTROL_MOD_SLEEP_STATUS];
    m_device.serialType                               = temp[NVM_EXTERNAL_DEVICE_SERIAL_TYPE];
    m_device.rs485TerminatorEnable                    = temp[NVM_RS485_TERMINATOR_ENABLE];
    m_device.in1Config                                = temp[NVM_IO_INPUT1_CONFIG];
    m_device.out1Config                               = temp[NVM_IO_OUTPUT1_CONFIG];
    m_device.out2Config                               = temp[NVM_IO_OUTPUT2_CONFIG];
    SetStaticIpFlag(temp[NVM_STATIC_IP_SETTING_FLAG]);
    m_device.csMultiplier                 = temp[NVM_CS_MULTIPLIER];

}

static void updateSettings(){
    // Default if not set to flash memory
    if (m_ControlStatus.control_sleep_status == 0xff){
        m_ControlStatus.control_sleep_status = false;
    }
    if (m_device.powerSupply == 0xff){
        m_device.powerSupply = POWER_SUPPLY_BPU;
    }
    if (m_device.serialType == 0xff){
        m_device.serialType = SERIAL_RS485;
        m_device.rs485TerminatorEnable = false;
    }
    if (m_device.rs485TerminatorEnable == 0xff){
        m_device.rs485TerminatorEnable = false;
    }
    if (m_device.currentSensorType == 0xff){
        m_device.currentSensorType = CURRENT_TYPE_200_AMP;
    }
    if (m_device.csMultiplier == 0xff){
        m_device.csMultiplier = MIN_CURRENT_SENSOR_MULTIPLIER;
    }

    if (m_device.current_baseline_low == 0xff){
        m_device.current_baseline_low = CURRENT_SENSOR_BASE_LINE;
    }

    if (m_device.current_baseline_high == 0xff){
        m_device.current_baseline_high = CURRENT_SENSOR_BASE_LINE;
    }

    if (m_configParam.max_shunting_cell_voltage == 0xff){
        m_configParam.max_shunting_cell_voltage = 3500;
    }

    if (m_configParam.min_shunting_cell_voltage == 0xff){
       m_configParam.min_shunting_cell_voltage = 3300;
    }

    if (m_configParam.sleep_voltage_threshold == 0xff){
       m_configParam.sleep_voltage_threshold = 2900;
    }

    if (m_configParam.max_critical_cell_voltage_threshold == 0xff){
        m_configParam.max_critical_cell_voltage_threshold = 3600;
    }

    if (m_configParam.min_critical_cell_voltage_threshold == 0xff){
        m_configParam.min_critical_cell_voltage_threshold = 3100;
    }

    if (m_configParam.max_cell_resistance == 0xff){
        m_configParam.max_cell_resistance = 2000;
    }

    if (m_configParam.max_ntc_resistance == 0xff){
        m_configParam.max_ntc_resistance = 4160;
    }

    if (m_configParam.min_ntc_resistance == 0xff){
        m_configParam.min_ntc_resistance = 28223;
    }

    if (m_configParam.max_shunt_ntc == 0xff){
        m_configParam.max_shunt_ntc = 1710;
    }

    if (m_configParam.min_shunt_ntc == 0xff){
        m_configParam.min_shunt_ntc = 28223;
    }

    if (m_configParam.ntc_resistance_hyst == 0xff){
        m_configParam.ntc_resistance_hyst = 743;
    }

    if (m_configParam.cell_volt_hyst == 0xff){
        m_configParam.cell_volt_hyst = 30;
    }

}

static void controller_system_fault_init(){

    for (int x=SYSTEMFAULT_CHECKSUMERROR; x < SYSTEM_FAULT_MAX_INDEX; x++){
        m_controller_system_fault[x].id = x;
        m_controller_system_fault[x].title = m_controller_system_fault_title[x];
    }

    m_controller_system_fault[SYSTEMFAULT_CHECKSUMERROR].status = OK; // Initial state the controller module shall not have any checksum error thus Pass or OK.
    m_controller_system_fault[SYSTEMFAULT_CHECKSUMERROR].description = "";

    m_controller_system_fault[SYSTEMFAULT_BPU_COMMUNICATION_STATUS].status = FAIL; // Initial state the controller shall have no communication with bpu thus failed.
    m_controller_system_fault[SYSTEMFAULT_BPU_COMMUNICATION_STATUS].description = "Set to fail if no BPU is requesting data to this controller module for a certain time.";
}

static void flashingStatusLed(uint8_t cntr, uint16_t delay)
{
    for ( int x = 0; x < cntr; x++)
    {
        LED_STATUS_TOGGLE();
        vTaskDelay(delay/portTICK_PERIOD_MS);
    }
}

#ifdef DUMMY_CELL_DATA_TEST
void dummy_populating_cells(uint8_t start){

    char *fw_ptr;
    char *dummy = "dummy";

    m_totalCellsPaired = 40;

    if (s_dummy_volt_counter <= 5){
        s_dummy_volt += 3;
        s_dummy_volt_counter++;
    }else{
        s_dummy_volt_counter = 0;
        s_dummy_volt = 3200;
    }

    for (int x = 1; x <= m_totalCellsPaired; x++){
        m_CellData[x].status = true;
        m_CellData[x].volt = s_dummy_volt+x;
        m_CellData[x].resistance = 500;
        m_CellData[x].ntc_res = 8457;
        m_CellData[x].ntc_res_external = 10000;
        m_CellData[x].cell_alarm_status = false;
        m_CellData[x].cell_shunt_status = false;
        m_CellData[x].cell_sleep_request = false;
        m_CellData[x].cell_sleep_status = false;

        m_CellData[x].voltage_offset = 0;
        m_CellData[x].temperature_offSet = 0;
        m_CellData[x].resistance_offSet = 0;
        m_CellData[x].post_resistance = 500;
        m_CellData[x].initial_resistance = 500;

        fw_ptr = m_CellData[x].fwVer;
        snprintf(fw_ptr,12 ,"%s_%d",dummy,x);

        if (x == 1){
            m_CellData[x].current = 0;
        }else{
            m_CellData[x].current = -999;
        }
    }

    if (start == 1){
        FlashWrite(m_NVM_KeyString[NVM_TOTAL_CELLSPAIRED], m_totalCellsPaired);
        cell_data_suspend_task();
        ESP_LOGW(CONTROL_MANAGER_TAG,"DUMMY CELL DATA ACTIVATED WITH NUMBER OF CELLS SET TO: %d", m_totalCellsPaired);
    }

}
#endif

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
    updateSettings();
    adc_init();

    getMacAddress();
    uart_device_init();
    ProcessCommandInit();


    if ( m_totalCellsPaired == 0xff || m_totalCellsPaired > REGRISTERED_CELLS_MAX){
        //ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid total number of paired cells. m_totalCellsPaired: %d", m_totalCellsPaired);
        ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid total number of paired cells. m_totalCellsPaired: %"PRIu32, m_totalCellsPaired);
        ESP_LOGW(CONTROL_MANAGER_TAG, "Setting m_totalCellsPaired to 1");
        m_totalCellsPaired = 1;
    }
    //ESP_LOGI(CONTROL_MANAGER_TAG,"Total cells paired to this control is: %d", m_totalCellsPaired);
    ESP_LOGI(CONTROL_MANAGER_TAG,"Total cells paired to this control is: %"PRIu32, m_totalCellsPaired);

    CtrlMngrUpdateCellObjects();

//    ESP_LOGI(CONTROL_MANAGER_TAG,"Device Serial number: %s", m_device.controlSerialNumber);
    m_device.maximumAllowedPairedCells = REGRISTERED_CELLS_MAX;

    char *nfo = "nfo";
    UartTransmitMessage((uint8_t*)nfo, strlen(nfo),  UART_NUM_RADIO);

    if (m_deviceSerialNumFlag == 0xff){
        ESP_LOGW(CONTROL_MANAGER_TAG, "Set RFID Address of %s to msp430 chip.", m_device.controlSerialNumber);
        vTaskDelay(400/portTICK_PERIOD_MS);
        //Send srn command to msp430 chip to set the
        CommandRadioSetRfidAdr();
        vTaskDelay(400/portTICK_PERIOD_MS);
        setRadioConfigAddress();
        vTaskDelay(400/portTICK_PERIOD_MS);
        setRadioChannel();
    }

    const esp_app_desc_t *controllerVer;
    controllerVer = esp_ota_get_app_description();
    ESP_LOGI(CONTROL_MANAGER_TAG, "Firmware version: %s, Compile Date: %s, Time: %s",controllerVer->version, controllerVer->date, controllerVer->time);

    m_device.controller_fw_version = controllerVer->version;


    char *radioVer = "ver";
    UartTransmitMessage((uint8_t*)radioVer, strlen(radioVer),  UART_NUM_RADIO);

    char cellVer[CELLBUFFERTRANSMITSIZE];
    snprintf(cellVer, CELLBUFFERTRANSMITSIZE,"ver 1");
    UartTransmitMessage((uint8_t *)&cellVer, CELLBUFFERTRANSMITSIZE, UART_NUM_CELL);

    cell_data_init();
    pairing_init();
    external_pairing_init();
    BpuPairingProcessInit();
    controller_system_fault_init();


#ifdef DUMMY_CELL_DATA_TEST
    dummy_populating_cells(1);
#endif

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
 * Function     : CtrlMngrGetDeviceSrn
 * Description  : Returns the control serial number
 * Parameters   :
 * Returns      : Returns the control serial number
 */
char *CtrlMngrGetFirmwareVer(){
    return m_device.controller_fw_version;
}

/*
 * Function     : CtrlMngrGetConfigParam
 * Description  :
 * Parameters   :
 * Returns      : Returns the address of m_configParam
 */
cell_configuration_parameter_t *CtrlMngrGetConfigParam()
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
cell_data_t CtrlMngrGetCellData(uint8_t cellid){
    ESP_LOGD(CONTROL_MANAGER_TAG,"m_CellData[%d].cellid: %d", cellid, m_CellData[cellid].cellid );
    return m_CellData[cellid];
}

cell_data_t *CtrlMngrGetCellData2(uint8_t cellid){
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
    ESP_LOGW(CONTROL_MANAGER_TAG,"CtrlMngrUpdateConfigParam with config type: %d, value[0]: %d, value[1]: %d",type, value[0],value[1]);

    switch(type)
    {

    case BMS_CELL_CFG_SHUNTING_VOLT:
    {
        if (m_configParam.max_shunting_cell_voltage != value[0] || m_configParam.min_shunting_cell_voltage != value[1]){

            m_configParam.max_shunting_cell_voltage = value[0];
            m_configParam.min_shunting_cell_voltage = value[1];

            if (FlashWrite(m_NVM_KeyString[NVM_SHUNTING_CELL_VOLT_MAX],m_configParam.max_shunting_cell_voltage)){
                ret = FlashWrite(m_NVM_KeyString[NVM_SHUNTING_CELL_VOLT_MIN],m_configParam.min_shunting_cell_voltage);
            } else {
                ret = false;
            }
        }

        break;
    }
    case BMS_CELL_CFG_CRITICAL_VOLT:
    {
        if (m_configParam.max_critical_cell_voltage_threshold != value[0] || m_configParam.min_critical_cell_voltage_threshold != value[1]){

            m_configParam.max_critical_cell_voltage_threshold = value[0];
            m_configParam.min_critical_cell_voltage_threshold = value[1];

            if (FlashWrite(m_NVM_KeyString[NVM_CRITICAL_CELL_THRESHOLD_MAX],m_configParam.max_critical_cell_voltage_threshold)){
                ret =FlashWrite(m_NVM_KeyString[NVM_CRITICAL_CELL_THRESHOLD_MIN],m_configParam.min_critical_cell_voltage_threshold);
            } else {
                ret = false;
            }
        }
        break;
    }
    case BMS_CELL_CFG_NTC_RES:
    {
        if (m_configParam.max_ntc_resistance != value[0] || m_configParam.min_ntc_resistance != value[1]){

            m_configParam.max_ntc_resistance = value[0];
            m_configParam.min_ntc_resistance = value[1];

            if (FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_MAX],m_configParam.max_ntc_resistance)){
                ret = FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_MIN],m_configParam.min_ntc_resistance);
            } else {
                ret = false;
            }
        }
        break;
    }
    case BMS_CELL_CFG_SHNT_RTC:
    {
        if (m_configParam.max_shunt_ntc != value[0] || m_configParam.min_shunt_ntc != value[1]){

            m_configParam.max_shunt_ntc = value[0];
            m_configParam.min_shunt_ntc = value[1];

            if (FlashWrite(m_NVM_KeyString[NVM_SHUNT_NTC_MAX],m_configParam.max_shunt_ntc)){
                ret = FlashWrite(m_NVM_KeyString[NVM_SHUNT_NTC_MIN],m_configParam.min_shunt_ntc);
            } else {
                ret = false;
            }
        }

        break;
    }
    case BMS_CELL_CFG_CELL_RES:
    {
        if (m_configParam.max_cell_resistance != value[0]){
            m_configParam.max_cell_resistance = value[0];
            ret = FlashWrite(m_NVM_KeyString[NVM_CELL_HIGH_RESISTANCE],m_configParam.max_cell_resistance);
        }
        break;
    }
    case BMS_CELL_CFG_VOLT_HYST:
    {
        if (m_configParam.cell_volt_hyst != value[0]){
            m_configParam.cell_volt_hyst = value[0];
            ret = FlashWrite(m_NVM_KeyString[NVM_CELL_VOLT_HYST],m_configParam.cell_volt_hyst);
        }
        break;
    }
    case BMS_CELL_CFG_NTC_HYST:
    {
        if (m_configParam.ntc_resistance_hyst != value[0]){
            m_configParam.ntc_resistance_hyst = value[0];
            ret = FlashWrite(m_NVM_KeyString[NVM_CELL_NTC_RES_HYST],m_configParam.ntc_resistance_hyst) ? true : false;
        }
        break;
    }
    case BMS_CELL_CFG_LOW_BATT:
    {
        if (m_configParam.sleep_voltage_threshold != value[0]){

            m_configParam.sleep_voltage_threshold = value[0];
            ret = FlashWrite(m_NVM_KeyString[NVM_CELL_SLEEP_VOLTAGE_THRESH],m_configParam.sleep_voltage_threshold) ? true : false;

        }
        break;
    }
    case BMS_CELL_CFG_LINK_IDLE:
        // nothing to do.... this is radio related stuff.
    case BMS_CELL_CFG_CALIB_CELL_VOLT:
    case BMS_CELL_CFG_CALIB_CELL_TEMP:
    case BMS_CELL_CFG_CALIB_CELL_RESISTANCE:
    case BMS_CELL_CFG_CALIB_CELL_CURRENT:
    case BMS_CELL_CFG_CELL_POST_RESISTANCE:
    case BMS_CELL_CFG_CELL_INITIAL_RESISTANCE:
    case BMS_CELL_CFG_CALIB_RESET:
        // nothing to do.... this is specific to a cell module reference offset and post/initial resistance.
        break;

/*
 * Below are for the device related configurations
 */
    case BMS_CONTROL_CFG_POWERSUPPLY:
    {
    //POWER_SUPPLY_BATTERY_CONNECTED =0,
    //POWER_SUPPLY_EXTERNAL,
    //POWER_SUPPLY_BPU

        if ( value[0] == POWER_SUPPLY_BATTERY || value[0] == POWER_SUPPLY_EXTERNAL || value[0] == POWER_SUPPLY_BPU) {
            if(m_device.powerSupply != value[0]){
                m_device.powerSupply = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_POWERSUPPLY], m_device.powerSupply) ? true : false;            }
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
                g_HwConfigChangeFromPrevious = true;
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
             value[0] == CURRENT_TYPE_50_AMP  ||
             value[0] == CURRENT_TYPE_25_AMP  ||
             value[0] == CURRENT_TYPE_600_AMP  ||
             value[0] == CURRENT_TYPE_800_AMP  ||
             value[0] == CURRENT_TYPE_1000_AMP  ){

            if (m_device.currentSensorType != value[0]){
                m_device.currentSensorType = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_ADC_CURRENTSENSORTYPE], m_device.currentSensorType) ? true : false;
                g_HwConfigChangeFromPrevious = true;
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

    case BMS_CONTROL_CFG_SENSOR_MULTIPLIER:
    {
        if ( value[0] >= MIN_CURRENT_SENSOR_MULTIPLIER && value[0] <= MAX_CURRENT_SENSOR_MULTIPLIER) {
            if (m_device.csMultiplier != value[0]){
                m_device.csMultiplier = value[0];
                ret = FlashWrite(m_NVM_KeyString[NVM_CS_MULTIPLIER], m_device.csMultiplier) ? true : false;
            }
        }else{
            ESP_LOGE(CONTROL_MANAGER_TAG, "Invalid value for cs multiplier, %d ",value[0] );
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
 * Function     : CtrlMngrGetControlInfo
 * Description  : Gets the control device information
 * Parameters   : cellid
 * Returns      : None
 */
ControllerDeviceInfo_t *CtrlMngrControlInfo(){
    return &m_device;
}

control_system_alarm_t *control_system_alarm(){
    return &m_control_system_alarm;
}

void CtrlMngrRestartController()
{
    for ( int x = 5; x > 0;x-- )
    {
        ESP_LOGW(CONTROL_MANAGER_TAG, "ESP to reset in %d",x);
        vTaskDelay(1000/portTICK_PERIOD_MS);
    }
    esp_restart();
}

system_fault_t *get_controller_system_fault(int system_fault_id){
    if (system_fault_id >= SYSTEM_FAULT_MAX_INDEX){
        ESP_LOGE(CONTROL_MANAGER_TAG,"Invalid system fault index: %d",system_fault_id);
    }
    return &m_controller_system_fault[system_fault_id];
}


void CtrlMngrLoop()
{
    ProcessCommandConfigure();
    BpuPairingProcessOp();
}


