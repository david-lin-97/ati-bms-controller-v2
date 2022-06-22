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
#include "esp_adc_cal.h"

#include "Adc.h"


#define ADC2_CHANNEL              ADC2_CHANNEL_1
#define ADC_ATTENUATION           ADC_ATTEN_DB_11
#define ADC_CALI_SCHEME           ESP_ADC_CAL_VAL_EFUSE_TP_FIT
#define MOVING_AVG_SIZE           8
#define SAMPLING_SIZE             16

typedef struct{ __attribute__((__packed__))
        int averageBuffer[MOVING_AVG_SIZE];
        int bufferPos;
        long sum;
}MovingAvedef_t;

static const char *ADC_TAG = "ADC2";

static uint16_t m_Adc_raw;
uint32_t m_Voltage;;
static uint16_t m_CurrentData;

static esp_adc_cal_characteristics_t m_Adc2_chars;
static bool m_calibrationEnable;
static MovingAvedef_t m_CurrentMovingAve;

#define CURRENT_BASE_LINE 3090

/*
 * Function     :scaleCurrent
 * Description  :scaleCurrent
 * Parameters   :
 * Returns      :
 */
static uint16_t scaleCurrent(uint16_t adcRawVal)
{
    uint16_t scaledCurrent =0;
    scaledCurrent = adcRawVal;

//    if(scaledCurrent > 3)
    if(scaledCurrent > CURRENT_BASE_LINE)
    {
        scaledCurrent -= CURRENT_BASE_LINE;
        scaledCurrent >>= 2;
    }
    return scaledCurrent;
}

/*
 * Function     :movingAvg
 * Description  :movingAvg
 * Parameters   :
 * Returns      :
 */
static uint16_t movingAvg(int *ptrArrNumbers, long *ptrSum, int pos, int len, int nextNum)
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
 * Description  : Reading the raw data from the current sensor
 * Parameters   :
 * Returns      :
 */
static uint16_t readAdcChannel(void)
{
    esp_err_t ret = ESP_OK;
    m_Voltage = 0;

    do {
        ret = adc2_get_raw(ADC2_CHANNEL, ADC_WIDTH_BIT_DEFAULT, (int*)&m_Adc_raw);
    } while (ret == ESP_ERR_INVALID_STATE);
    ESP_ERROR_CHECK(ret);
    ESP_LOGD(ADC_TAG, "raw  data: %d", m_Adc_raw);

    if (m_calibrationEnable) {
        m_Voltage = esp_adc_cal_raw_to_voltage(m_Adc_raw, &m_Adc2_chars);
        ESP_LOGD(ADC_TAG, "cali data: %d mV", m_Voltage);
    }
    return m_Adc_raw;
}

/*
 * Function     : AdcMeasureCurrent
 * Description  : Current measurement sampling
 * Parameters   :
 * Returns      :
 */
void AdcMeasureCurrent(void)
{
    uint16_t scaledCurrent =0;
    uint16_t currentSamples[SAMPLING_SIZE];

    int len = sizeof( m_CurrentMovingAve.averageBuffer) / sizeof( int );

    for ( int i = 0; i <= SAMPLING_SIZE; i++ )
    {
        currentSamples[i] = scaleCurrent(readAdcChannel());
        scaledCurrent += currentSamples[i];
    }

    scaledCurrent >>=4;

    m_CurrentData = movingAvg(m_CurrentMovingAve.averageBuffer, &m_CurrentMovingAve.sum, m_CurrentMovingAve.bufferPos, len, scaledCurrent);

    m_CurrentMovingAve.bufferPos++;
    if (m_CurrentMovingAve.bufferPos >= len){
        m_CurrentMovingAve.bufferPos = 0;
    }
}

/*
 * Function     :AdcGetCurrentData
 * Description  :AdcGetCurrentData
 * Parameters   :
 * Returns      :
 */
uint16_t AdcGetCurrentData(void)
{
    ESP_LOGI(ADC_TAG, "raw  data:  %d", m_Adc_raw);
    ESP_LOGI(ADC_TAG, "cali  data: %d", m_Voltage);
    return m_CurrentData;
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
    ESP_ERROR_CHECK(adc2_config_channel_atten(ADC2_CHANNEL, ADC_ATTENUATION));
}


