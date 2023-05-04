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

#define ADC_ATTENUATION           ADC_ATTEN_DB_11
#define ADC_CALI_SCHEME           ESP_ADC_CAL_VAL_EFUSE_TP_FIT
#define MOVING_AVG_SIZE           4
#define SAMPLING_SIZE             16

#define LOW_CURRENT_CRITERIA      80  // Tested with David to come up with the low current criteria.
#define CURRENT_SENSOR_BASE_LINE  1551

typedef struct{ __attribute__((__packed__))
        int averageBuffer[MOVING_AVG_SIZE];
        int bufferPos;
        long sum;
}MovingAvedef_t;

static const char *ADC_TAG = "ADC2";

static uint16_t m_Adc_raw;
uint32_t m_AdcVoltage;;
static int16_t m_CurrentMovingAveDataLow;
static int16_t m_CurrentMovingAveDataHigh;

static esp_adc_cal_characteristics_t m_Adc2_chars;
static bool m_calibrationEnable;
static MovingAvedef_t m_CurrentLow;
static MovingAvedef_t m_CurrentHigh;


uint16_t m_current_sensor_baseline_low;
uint16_t m_current_sensor_baseline_high;
uint8_t  m_CurrentSensorType;
int16_t m_VoltageFactor = 388;



/*
 * Function     :scaleCurrent
 * Description  :scaleCurrent
 * Parameters   :
 * Returns      :
 */
static int16_t scaleCurrent(uint16_t adcRawVal, uint8_t high_low)
{
    int16_t scaledCurrent =0;
    scaledCurrent = adcRawVal;

    ESP_LOGD(ADC_TAG, " scaledCurrent before before substracting baseline is %d",scaledCurrent);

    if(scaledCurrent > 3){
        if (high_low == ADC2_CHANNEL_LOW){
            scaledCurrent -= m_current_sensor_baseline_low;
            ESP_LOGI(ADC_TAG, " low scaledCurrent: %d",scaledCurrent);
        }else if (high_low == ADC2_CHANNEL_HIGH){
            scaledCurrent -= m_current_sensor_baseline_high;
            ESP_LOGI(ADC_TAG, " high scaledCurrent %d",scaledCurrent);
        }
    }

    return (scaledCurrent * m_CurrentSensorType / m_VoltageFactor);
}

/*
 * Function     :movingAvg
 * Description  :movingAvg
 * Parameters   :
 * Returns      :
 */
static int16_t movingAvg(int *ptrArrNumbers, long *ptrSum, int pos, int len, int nextNum)
{
  //Subtract the oldest number from the prev sum, add the new number
  *ptrSum = *ptrSum - ptrArrNumbers[pos] + nextNum;

  //Assign the nextNum to the position in the array
  ptrArrNumbers[pos] = nextNum;

  //return the average
  return *ptrSum / len;
}

/*
 * Function     : readAdcChannel
 * Description  : Reading the raw data from the current sensor depending on the channels
 * Parameters   : adc2_channel : ADC2_CHANNEL_LOW or ADC2_CHANNEL_HIGH
 *                adc_raw : adc raw value
 *                adc_voltage : adc voltage value
 * Returns      : None
 */
static void readAdcChannel(uint8_t adc2_channel, uint16_t *adc_raw, uint16_t *adc_voltage)
{
    esp_err_t ret = ESP_OK;
    m_AdcVoltage = 0;

    do {
        ret = adc2_get_raw(adc2_channel, ADC_WIDTH_BIT_DEFAULT, (int*)&m_Adc_raw);
    } while (ret == ESP_ERR_INVALID_STATE);
    ESP_ERROR_CHECK(ret);
    ESP_LOGD(ADC_TAG, "raw  data: %d", m_Adc_raw);

    if (m_calibrationEnable) {
        m_AdcVoltage = esp_adc_cal_raw_to_voltage(m_Adc_raw, &m_Adc2_chars);
        ESP_LOGD(ADC_TAG, "cali data: %d mV", m_AdcVoltage);
    }
    *adc_raw = m_Adc_raw;
    *adc_voltage = m_AdcVoltage;
}

/*
 * Function     : AdcMeasureCurrentLow
 * Description  : Current measurement sampling
 * Parameters   :
 * Returns      :
 */
void AdcMeasureCurrentLow(void)
{
    int32_t scaledCurrentAve =0;
    int32_t currentSamples =0 ;
    uint16_t adc_raw=0, adc_voltage=0;

    int len = sizeof( m_CurrentLow.averageBuffer) / sizeof( int );

    for ( int i = 0; i <= SAMPLING_SIZE; i++ )
    {
        readAdcChannel(ADC2_CHANNEL_LOW, &adc_raw, &adc_voltage);
        currentSamples += scaleCurrent(adc_raw, ADC2_CHANNEL_LOW);
    }

    scaledCurrentAve= currentSamples / SAMPLING_SIZE;
    scaledCurrentAve /= 11;

    m_CurrentMovingAveDataLow = movingAvg(m_CurrentLow.averageBuffer, &m_CurrentLow.sum, m_CurrentLow.bufferPos, len, scaledCurrentAve);

    m_CurrentLow.bufferPos++;
    if (m_CurrentLow.bufferPos >= len){
        m_CurrentLow.bufferPos = 0;
    }
}

/*
 * Function     : AdcMeasureCurrentHigh
 * Description  : Current measurement sampling
 * Parameters   :
 * Returns      :
 */
void AdcMeasureCurrentHigh(void)
{
    int32_t scaledCurrentAve =0;
    int32_t currentSamples =0 ;
    uint16_t adc_raw=0, adc_voltage=0;

    int len = sizeof( m_CurrentHigh.averageBuffer) / sizeof( int );

    for ( int i = 0; i <= SAMPLING_SIZE; i++ )
    {
        readAdcChannel(ADC2_CHANNEL_HIGH, &adc_raw, &adc_voltage);
        currentSamples += scaleCurrent(adc_raw, ADC2_CHANNEL_HIGH);
    }

    scaledCurrentAve= currentSamples / SAMPLING_SIZE;

    m_CurrentMovingAveDataHigh = movingAvg(m_CurrentHigh.averageBuffer, &m_CurrentHigh.sum, m_CurrentHigh.bufferPos, len, scaledCurrentAve);

    m_CurrentHigh.bufferPos++;
    if (m_CurrentHigh.bufferPos >= len){
        m_CurrentHigh.bufferPos = 0;
    }
}


/*
 * Function     :AdcGetCurrentData
 * Description  :The moving average current data
 * Parameters   :
 * Returns      : curret measured moving average data.
 */
int16_t AdcGetCurrentData(void)
{
    int16_t movingAve;
    ControllerDeviceInfo_t *deviceInfo;
    deviceInfo = CtrlMngrControlInfo();

    ESP_LOGI(ADC_TAG, "raw  data:  %d", m_Adc_raw);
    ESP_LOGI(ADC_TAG, "voltage  data: %d", m_AdcVoltage);

    movingAve = abs(m_CurrentMovingAveDataLow) < LOW_CURRENT_CRITERIA ? m_CurrentMovingAveDataLow : m_CurrentMovingAveDataHigh;
    return (movingAve * deviceInfo->csMultiplier);
}

/*
 * Function     :AdcCalibrationInit
 * Description  :AdcCalibrationInit
 * Parameters   :
 * Returns      :
 */
void AdcCalibrationInit(void)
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
        esp_adc_cal_characterize(ADC_UNIT_2, ADC_ATTENUATION, ADC_WIDTH_BIT_DEFAULT, 0, &m_Adc2_chars);
    } else {
        ESP_LOGE(ADC_TAG, "Invalid arg");
    }
    m_calibrationEnable = cali_enable;
    ESP_ERROR_CHECK(adc2_config_channel_atten(ADC2_CHANNEL_LOW, ADC_ATTENUATION));
    ESP_ERROR_CHECK(adc2_config_channel_atten(ADC2_CHANNEL_HIGH, ADC_ATTENUATION));

    //By default, set these baseline for current sensor type of 200Amp.
    m_current_sensor_baseline_low = CURRENT_SENSOR_BASE_LINE;
    m_current_sensor_baseline_high = CURRENT_SENSOR_BASE_LINE;
    m_CurrentSensorType = CtrlMngrControlInfo()->currentSensorType;

}

/*
 * Function     : AdcEvalCurrentBaseline
 * Description  : Evaluates the current baseline.
 *              : IMPORTANT: HW setup - Current Transformer(ex. HSTS016L) should NOT
 *                be connected to any wiresin order to get the baseline current.
 * Parameters   :
 * Returns      :
 */
bool AdcEvalCurrentBaseline(uint16_t *currentSensorBaseline, uint16_t *adcVoltage, uint8_t high_low)
{

    //Get a good sample size of the raw data....
    uint32_t currentSamples = 0;
    uint32_t calibVoltageSamples = 0;
    uint16_t adc_raw, adc_voltage;
    uint16_t adc_raw_average, adc_voltageg_ave;

    for ( int i = 0; i <= SAMPLING_SIZE; i++)
    {
        readAdcChannel(high_low, &adc_raw, &adc_voltage);
        currentSamples+= adc_raw;
        calibVoltageSamples+= adc_voltage;
        vTaskDelay(50/portTICK_PERIOD_MS);
    }

    adc_raw_average = currentSamples / SAMPLING_SIZE;
    adc_voltageg_ave = calibVoltageSamples / SAMPLING_SIZE;

    *currentSensorBaseline = adc_raw_average;
    *adcVoltage = adc_voltageg_ave;

    // This is to check that we are in the range of 2500 mV when we are setting for the baseline.
    // 2500 voltage is the value that means no current is flowing in the current transformer.
    if ( adc_voltageg_ave > 1400 && adc_voltageg_ave < 1600 )
    {
        if (high_low == ADC2_CHANNEL_LOW) {
            m_current_sensor_baseline_low = adc_raw_average;
            FlashWrite( m_NVM_KeyString[NVM_ADC_BASELINE_LOW], m_current_sensor_baseline_low );

        }else if(high_low == ADC2_CHANNEL_HIGH){
            m_current_sensor_baseline_high = adc_raw_average;
            FlashWrite( m_NVM_KeyString[NVM_ADC_BASELINE_HIGH], m_current_sensor_baseline_high );
        }
        return true;
    }
    else
    {
        return false;
    }
}

/*
 * Function     : AdcSetCurrentSensorType
 * Description  : Sets the current sensor type to be used during scaling.
 * Parameters   : See Adc.h for the current sensor type
 * Returns      :
 */
void AdcSetCurrentSensorType(uint8_t type){
    m_CurrentSensorType = type;
}

