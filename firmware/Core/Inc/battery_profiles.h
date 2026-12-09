#ifndef INC_BATTERY_PROFILES_H_
#define INC_BATTERY_PROFILES_H_

#include <stdint.h>

typedef struct {
    const char *name;
    float capacity_ah;          // Capacidade nominal (2.05 Ah para EV3 45501)
    float v_nominal;            // Tensão nominal (7.40 V)
    float v_max_cv;             // Tensão máxima de regulação CV (8.40 V)
    float v_ovp_cutoff;         // Corte de sobretensão (8.50 V -> 4.25 V/célula)
    float v_uvp_fault;          // Tensão mínima anormal / curto (5.00 V)
    float i_charge_normal;      // Corrente modo moderado (0.60 A)
    float i_charge_fast;        // Corrente modo rápido (1.20 A)
    float i_termination;        // Corrente de fim de carga / cauda (0.11 A)
    float temp_max_c;           // Limite superior térmico (45.0 °C)
    float temp_min_c;           // Limite inferior térmico (5.0 °C)
    uint32_t max_charge_time_s; // Timeout de segurança (4 horas = 14400 s)
} BatteryProfile_t;

static const BatteryProfile_t PROFILE_LEGO_EV3_45501 = {
    .name              = "LEGO EV3 45501",
    .capacity_ah       = 2.05f,
    .v_nominal         = 7.40f,
    .v_max_cv          = 8.40f,
    .v_ovp_cutoff      = 8.50f,
    .v_uvp_fault       = 5.00f,
    .i_charge_normal   = 0.60f,
    .i_charge_fast     = 1.20f,
    .i_termination     = 0.11f,
    .temp_max_c        = 45.0f,
    .temp_min_c        = 5.0f,
    .max_charge_time_s = 14400U
};

#endif /* INC_BATTERY_PROFILES_H_ */
