#include "sensors_ntc.h"
#include <math.h>
#include <stddef.h>

bool NTC_ConvertToCelsius(uint32_t raw_adc, float *temp_out) {
    if (temp_out == NULL) return false;

    /* Detecta curto-circuito no NTC ou circuito aberto antes de dividir */
    if (raw_adc < NTC_ADC_MIN_VALID || raw_adc > NTC_ADC_MAX_VALID) {
        return false;
    }

    /* Divisor com R_series no topo (3.3V) e NTC na base (GND) */
    float adc_f = (float)raw_adc;
    float r_ntc = NTC_R_SERIES_OHM * (adc_f / (NTC_ADC_MAX - adc_f));

    /* Equação do parâmetro Beta */
    float inv_t = (1.0f / NTC_T0_KELVIN) + (1.0f / NTC_BETA_K) * logf(r_ntc / NTC_R0_OHM);
    float temp_k = 1.0f / inv_t;

    *temp_out = temp_k - 273.15f;
    return true;
}
