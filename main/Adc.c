/*
 * Adc.c
 *
 *  Created on: 20 June 2022
 *      Author: Marc.Lozarita
 */


#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/adc.h"


#include "Adc.h"
#include "Flash.h"
#include "ControlManager.h"
#include "inttypes.h"

#define ADC_ATTENUATION           ADC_ATTEN_DB_11
#define ADC_CALI_SCHEME           ESP_ADC_CAL_VAL_EFUSE_TP_FIT
#define MOVING_AVG_SIZE           4
#define SAMPLING_SIZE             16

#define LOW_CURRENT_FACTOR        14  // Tested with David to come up with the low current criteria.
#define UNCALIBRATED_VOLTAGE      50


typedef struct{ __attribute__((__packed__))
        int averageBuffer[MOVING_AVG_SIZE];
        int bufferPos;
        long sum;
}MovingAvedef_t;

static const char *ADC_TAG = "ADC2";

static uint16_t s_Adc_raw;
uint32_t s_adc_voltage;;
static int16_t s_current_moving_ave_data_low;
static int16_t s_current_moving_ave_data_high;

static esp_adc_cal_characteristics_t m_adc2_chars;
static bool s_calibration_enable;
static MovingAvedef_t s_current_low;
static MovingAvedef_t s_current_high;

static int16_t s_voltage_factor = 388;



//static int16_t s_voltage_factor = 336;



static int get_low_current_criteria(){
    return (CtrlMngrControlInfo()->currentSensorType * LOW_CURRENT_FACTOR) / 100;
}

/*
 * Function     :scale_current
 * Description  :scale_current
 * Parameters   :
 * Returns      :
 */
static int16_t scale_current(uint16_t adcRawVal, uint8_t high_low)
{
    int16_t scaledCurrent =0;
    scaledCurrent = adcRawVal;
    uint16_t current_sensor_type = CtrlMngrControlInfo()->currentSensorType;


    ESP_LOGD(ADC_TAG, " scaledCurrent before before substracting baseline is %d",scaledCurrent);

    if(scaledCurrent > 3){
        if (high_low == ADC2_CHANNEL_LOW){
            scaledCurrent -= CtrlMngrControlInfo()->current_baseline_low;
            ESP_LOGD(ADC_TAG, " low scaledCurrent: %d",scaledCurrent);

        }else if (high_low == ADC2_CHANNEL_HIGH){
            scaledCurrent -= CtrlMngrControlInfo()->current_baseline_high;
            ESP_LOGD(ADC_TAG, " high scaledCurrent %d",scaledCurrent);
        }
    }

    return (scaledCurrent * current_sensor_type / s_voltage_factor);
}

/*
 * Function     :moving_avg
 * Description  :moving_avg
 * Parameters   :
 * Returns      :
 */
static int16_t moving_avg(int *ptrArrNumbers, long *ptrSum, int pos, int len, int nextNum)
{
  //Subtract the oldest number from the prev sum, add the new number
  *ptrSum = *ptrSum - ptrArrNumbers[pos] + nextNum;

  //Assign the nextNum to the position in the array
  ptrArrNumbers[pos] = nextNum;

  //return the average
  return *ptrSum / len;
}

/*
 * Function     : read_adc_channel
 * Description  : Reading the raw data from the current sensor depending on the channels
 * Parameters   : adc2_channel : ADC2_CHANNEL_LOW or ADC2_CHANNEL_HIGH
 *                adc_raw : adc raw value
 *                adc_voltage : adc voltage value
 * Returns      : None
 */
static void read_adc_channel(uint8_t adc2_channel, uint16_t *adc_raw, uint16_t *adc_voltage)
{
    esp_err_t ret = ESP_OK;
    s_adc_voltage = 0;

    do {
        ret = adc2_get_raw(adc2_channel, ADC_WIDTH_BIT_DEFAULT, (int*)&s_Adc_raw);
    } while (ret == ESP_ERR_INVALID_STATE);
    ESP_ERROR_CHECK(ret);
    ESP_LOGD(ADC_TAG, "received data from adc2_get_raw(): %d", s_Adc_raw);

    if (s_calibration_enable) {
        s_adc_voltage = esp_adc_cal_raw_to_voltage(s_Adc_raw, &m_adc2_chars);
        ESP_LOGD(ADC_TAG, "received data from esp_adc_cal_raw_to_voltage(): %"PRIu32, s_adc_voltage);
    }
    *adc_raw = s_Adc_raw;
    *adc_voltage = s_adc_voltage;
}

/*
 * Function     : read_adc_channel
 * Description  : Current measurement sampling
 * Parameters   :
 * Returns      :
 */
void adc_measure_current_low(void)
{
    int32_t scaledCurrentAve =0;
    int32_t currentSamples =0 ;
    uint16_t adc_raw=0, adc_voltage=0;

    int len = sizeof( s_current_low.averageBuffer) / sizeof( int );

    for ( int i = 0; i < SAMPLING_SIZE; i++ )
    {
        read_adc_channel(ADC2_CHANNEL_LOW, &adc_raw, &adc_voltage);
        currentSamples += scale_current(adc_raw, ADC2_CHANNEL_LOW);
    }

    if (adc_voltage < UNCALIBRATED_VOLTAGE){
        currentSamples = 0;
    }

    scaledCurrentAve= currentSamples / SAMPLING_SIZE;
    scaledCurrentAve /= 11;

    s_current_moving_ave_data_low = moving_avg(s_current_low.averageBuffer, &s_current_low.sum, s_current_low.bufferPos, len, scaledCurrentAve);

    s_current_low.bufferPos++;
    if (s_current_low.bufferPos >= len){
        s_current_low.bufferPos = 0;
    }
}

/*
 * Function     : adc_measure_current_high
 * Description  : Current measurement sampling
 * Parameters   :
 * Returns      :
 */
void adc_measure_current_high(void)
{
    int32_t scaledCurrentAve =0;
    int32_t currentSamples =0 ;
    uint16_t adc_raw=0, adc_voltage=0;

    int len = sizeof( s_current_high.averageBuffer) / sizeof( int );

    for ( int i = 0; i < SAMPLING_SIZE; i++ )
    {
        read_adc_channel(ADC2_CHANNEL_HIGH, &adc_raw, &adc_voltage);
        currentSamples += scale_current(adc_raw, ADC2_CHANNEL_HIGH);
    }

    if (adc_voltage < UNCALIBRATED_VOLTAGE){
        currentSamples = 0;
    }

    scaledCurrentAve= currentSamples / SAMPLING_SIZE;

    s_current_moving_ave_data_high = moving_avg(s_current_high.averageBuffer, &s_current_high.sum, s_current_high.bufferPos, len, scaledCurrentAve);

    s_current_high.bufferPos++;
    if (s_current_high.bufferPos >= len){
        s_current_high.bufferPos = 0;
    }
}


/*
 * Function     :adc_get_current
 * Description  :The moving average current data
 * Parameters   :
 * Returns      : curret measured moving average data.
 */
int16_t adc_get_current(void)
{
    int16_t movingAve;
    ControllerDeviceInfo_t *deviceInfo;
    deviceInfo = CtrlMngrControlInfo();

    ESP_LOGD(ADC_TAG, "s_Adc_raw:  %d", s_Adc_raw);
    ESP_LOGD(ADC_TAG, "s_adc_voltage: %"PRIu32, s_adc_voltage);

    movingAve = abs(s_current_moving_ave_data_low) < get_low_current_criteria() ? s_current_moving_ave_data_low : s_current_moving_ave_data_high;

    ESP_LOGD(ADC_TAG, "s_current_moving_ave_data_low: %d", s_current_moving_ave_data_low);
    ESP_LOGD(ADC_TAG, "s_current_moving_ave_data_high: %d", s_current_moving_ave_data_high);
    ESP_LOGD(ADC_TAG, "moving average current: %d", movingAve);
    ESP_LOGD(ADC_TAG, "low current criteria: %d", get_low_current_criteria());

    return (movingAve * deviceInfo->csMultiplier);
}

/*
 * Function     :adc_init
 * Description  : Initialize adc.
 * Parameters   :
 * Returns      :
 */
void adc_init(void)
{
    esp_err_t ret;
    bool cali_enable = false;

    esp_log_level_set(ADC_TAG, ESP_LOG_INFO);

    ret = esp_adc_cal_check_efuse(ADC_CALI_SCHEME);
    if (ret == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(ADC_TAG, "Calibration scheme not supported, skip software calibration");
    } else if (ret == ESP_ERR_INVALID_VERSION) {
        ESP_LOGW(ADC_TAG, "eFuse not burnt, skip software calibration");
    } else if (ret == ESP_OK) {
        cali_enable = true;
        esp_adc_cal_characterize(ADC_UNIT_2, ADC_ATTENUATION, ADC_WIDTH_BIT_DEFAULT, 0, &m_adc2_chars);
    } else {
        ESP_LOGE(ADC_TAG, "Invalid arg");
    }
    s_calibration_enable = cali_enable;
    ESP_ERROR_CHECK(adc2_config_channel_atten(ADC2_CHANNEL_LOW, ADC_ATTENUATION));
    ESP_ERROR_CHECK(adc2_config_channel_atten(ADC2_CHANNEL_HIGH, ADC_ATTENUATION));

    //By default, set these baseline for current sensor type of 200Amp.
    ESP_LOGI(ADC_TAG, "csb(L): %d", CtrlMngrControlInfo()->current_baseline_low);
    ESP_LOGI(ADC_TAG, "csb(H): %d",CtrlMngrControlInfo()->current_baseline_high);
}

/*
 * Function     : adc_calibrate_baseline
 * Description  : Evaluates the current baseline.
 *              : IMPORTANT: HW setup - Current Transformer(ex. HSTS016L) should NOT
 *                be connected to any wire since order to get the baseline current.
 * Parameters   :
 * Returns      :
 */
bool adc_calibrate_baseline(uint16_t *baseline, uint16_t *adcVoltage, uint8_t high_low)
{

    //Get a good sample size of the raw data....
    uint32_t currentSamples = 0;
    uint32_t calibVoltageSamples = 0;
    uint16_t adc_raw, adc_voltage;
    uint16_t adc_raw_average, adc_voltageg_ave;

    for ( int i = 0; i < SAMPLING_SIZE; i++)
    {
        read_adc_channel(high_low, &adc_raw, &adc_voltage);
        currentSamples+= adc_raw;
        calibVoltageSamples+= adc_voltage;
        vTaskDelay(50/portTICK_PERIOD_MS);
    }

    adc_raw_average = currentSamples / SAMPLING_SIZE;
    adc_voltageg_ave = calibVoltageSamples / SAMPLING_SIZE;

    *baseline = adc_raw_average;
    *adcVoltage = adc_voltageg_ave;

    // This is to check that we are in the range of 2500 mV when we are setting for the baseline.
    // 2500 voltage is the value that means no current is flowing in the current transformer.
    if ( adc_raw_average > 1000 && adc_raw_average < 1700 ){
        if (high_low == ADC2_CHANNEL_LOW) {
            CtrlMngrControlInfo()->current_baseline_low = adc_raw_average;
            FlashWrite( m_NVM_KeyString[NVM_ADC_BASELINE_LOW], adc_raw_average );

        }else if(high_low == ADC2_CHANNEL_HIGH){
            CtrlMngrControlInfo()->current_baseline_high = adc_raw_average;
            FlashWrite( m_NVM_KeyString[NVM_ADC_BASELINE_HIGH], adc_raw_average );
        }
        return true;
    }else{
        return false;
    }
}

