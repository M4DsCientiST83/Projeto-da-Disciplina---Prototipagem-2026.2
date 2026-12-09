#ifndef INC_SENSORS_NTC_H_
#define INC_SENSORS_NTC_H_

#include <stdint.h>
#include <stdbool.h>

/* Parâmetros do termistor NTC 103AT-2 (Semitec) e divisor de 10k */
#define NTC_R_SERIES_OHM    10000.0f
#define NTC_R0_OHM          10000.0f
#define NTC_T0_KELVIN       298.15f   /* 25.0 °C */
#define NTC_BETA_K          3435.0f
#define NTC_ADC_MAX         4095.0f

/* Limites de detecção de falha elétrica no sensor (-20 °C a +105 °C) */
#define NTC_ADC_MIN_VALID   250U      /* < ~0.20 V (> 105 °C ou curto/ruído GND) */
#define NTC_ADC_MAX_VALID   3700U     /* > ~2.98 V (< -20 °C ou cabo aberto) */

/**
 * @brief Converte leitura bruta de 12 bits do ADC1 para graus Celsius.
 * @param raw_adc Valor lido de HAL_ADC_GetValue (0 a 4095)
 * @param temp_out Ponteiro onde a temperatura em °C será armazenada
 * @return true se a leitura for eletricamente válida; false se aberto/em curto
 */
bool NTC_ConvertToCelsius(uint32_t raw_adc, float *temp_out);

#endif /* INC_SENSORS_NTC_H_ */
