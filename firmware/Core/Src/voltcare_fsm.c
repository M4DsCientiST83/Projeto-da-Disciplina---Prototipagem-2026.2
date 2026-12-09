#include "voltcare_fsm.h"
#include <stddef.h>

static const BatteryProfile_t *active_profile = NULL;
static const VoltCare_HAL_t   *active_hal     = NULL;
static float accumulated_ah = 0.0f;
static uint32_t termination_counter_ms = 0;

static float EstimateInitialSoC(float v_pack) {
    float v_cell = v_pack / 2.0f;
    if (v_cell <= 3.30f) return 0.0f;
    if (v_cell >= 4.20f) return 100.0f;
    return ((v_cell - 3.30f) / (4.20f - 3.30f)) * 100.0f;
}

void VoltCare_Init(const BatteryProfile_t *profile, const VoltCare_HAL_t *hal) {
    active_profile = profile;
    active_hal     = hal;
    if (active_hal != NULL) {
        active_hal->set_charge_output(false, false);
        active_hal->set_buzzer(false);
    }
    accumulated_ah = 0.0f;
    termination_counter_ms = 0;
}

void VoltCare_UpdateSafetyAndFSM(VoltCareTelemetry_t *data, float dt_s) {
    if (active_profile == NULL || active_hal == NULL || data == NULL) return;

    /* Lê o estado do hardware através da interface injetada */
    data->battery_present = active_hal->read_pack_present();
    data->fast_mode       = active_hal->read_fast_mode();

    /* 1. Supervisão de Segurança Prioritária (RF11, RF12, RNF04) */
    if (data->battery_present && data->state != STATE_ERRO) {
        if (data->temp_c > active_profile->temp_max_c) {
            data->fault = FAULT_OVERTEMP;
            data->state = STATE_ERRO;
        } else if (data->temp_c < active_profile->temp_min_c) {
            data->fault = FAULT_UNDERTEMP;
            data->state = STATE_ERRO;
        } else if (data->voltage_v > active_profile->v_ovp_cutoff) {
            data->fault = FAULT_OVERVOLTAGE;
            data->state = STATE_ERRO;
        } else if (data->voltage_v < active_profile->v_uvp_fault) {
            data->fault = FAULT_UNDERVOLTAGE;
            data->state = STATE_ERRO;
        } else if (data->current_a > (active_profile->i_charge_fast * 1.20f)) {
            data->fault = FAULT_OVERCURRENT;
            data->state = STATE_ERRO;
        } else if (data->elapsed_time_s > active_profile->max_charge_time_s) {
            data->fault = FAULT_TIMEOUT;
            data->state = STATE_ERRO;
        }
    }

    /* 2. Máquina de Estados Principal */
    switch (data->state) {
        case STATE_AGUARDANDO:
            active_hal->set_charge_output(false, false);
            active_hal->set_buzzer(false);
            data->fault = FAULT_NONE;
            data->elapsed_time_s = 0;
            data->remaining_time_s = 0;

            if (data->battery_present) {
                data->soc_percent = EstimateInitialSoC(data->voltage_v);
                accumulated_ah = (data->soc_percent / 100.0f) * active_profile->capacity_ah;
                termination_counter_ms = 0;
                data->state = STATE_CARREGANDO;
            }
            break;

        case STATE_CARREGANDO:
            if (!data->battery_present) {
                active_hal->set_charge_output(false, false);
                data->state = STATE_AGUARDANDO;
                break;
            }

            active_hal->set_charge_output(true, data->fast_mode);
            active_hal->set_buzzer(false);

            if (data->current_a > 0.0f) {
                accumulated_ah += (data->current_a * dt_s) / 3600.0f;
                if (accumulated_ah > active_profile->capacity_ah) {
                    accumulated_ah = active_profile->capacity_ah;
                }
                data->soc_percent = (accumulated_ah / active_profile->capacity_ah) * 100.0f;

                float remaining_ah = active_profile->capacity_ah - accumulated_ah;
                data->remaining_time_s = (uint32_t)((remaining_ah / data->current_a) * 3600.0f);
            }

            if (data->voltage_v >= (active_profile->v_max_cv - 0.10f) &&
                data->current_a <= active_profile->i_termination) {
                termination_counter_ms += (uint32_t)(dt_s * 1000.0f);
                if (termination_counter_ms >= 3000U) {
                    active_hal->set_charge_output(false, false);
                    data->soc_percent = 100.0f;
                    data->remaining_time_s = 0;
                    data->state = STATE_COMPLETA;
                }
            } else {
                termination_counter_ms = 0;
            }
            break;

        case STATE_COMPLETA:
            active_hal->set_charge_output(false, false);
            active_hal->set_buzzer(false);
            if (!data->battery_present) {
                data->state = STATE_AGUARDANDO;
            }
            break;

        case STATE_ERRO:
            active_hal->set_charge_output(false, false);
            active_hal->set_buzzer(true);
            if (!data->battery_present) {
                active_hal->set_buzzer(false);
                data->fault = FAULT_NONE;
                data->state = STATE_AGUARDANDO;
            }
            break;
    }
}

const char* VoltCare_GetStateString(VoltCareState_t state) {
    switch (state) {
        case STATE_AGUARDANDO: return "AGUARDANDO BATERIA";
        case STATE_CARREGANDO: return "CARREGANDO";
        case STATE_COMPLETA:   return "CARGA COMPLETA";
        case STATE_ERRO:       return "ERRO DE SISTEMA";
        default:               return "DESCONHECIDO";
    }
}

const char* VoltCare_GetFaultString(VoltCareFault_t fault) {
    switch (fault) {
        case FAULT_NONE:         return "SEM FALHAS";
        case FAULT_OVERTEMP:     return "SUPERAQUECIMENTO";
        case FAULT_UNDERTEMP:    return "TEMP. MUITO BAIXA";
        case FAULT_OVERVOLTAGE:  return "SOBRETENSAO";
        case FAULT_UNDERVOLTAGE: return "TENSAO ANORMAL";
        case FAULT_OVERCURRENT:  return "SOBRECORRENTE";
        case FAULT_TIMEOUT:      return "TEMPO EXCEDIDO";
        case FAULT_SENSOR_ERROR: return "FALHA DE SENSOR";
        default:                 return "ERRO DESCONHECIDO";
    }
}

const VoltCare_HAL_t* VoltCare_GetHAL(void) {
    return active_hal;
}
