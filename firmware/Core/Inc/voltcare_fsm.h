#ifndef INC_VOLTCARE_FSM_H_
#define INC_VOLTCARE_FSM_H_

#include <stdint.h>
#include <stdbool.h>
#include "battery_profiles.h"

typedef enum {
    STATE_AGUARDANDO = 0,
    STATE_CARREGANDO,
    STATE_COMPLETA,
    STATE_ERRO
} VoltCareState_t;

typedef enum {
    FAULT_NONE = 0,
    FAULT_OVERTEMP,
    FAULT_UNDERTEMP,
    FAULT_OVERVOLTAGE,
    FAULT_UNDERVOLTAGE,
    FAULT_OVERCURRENT,
    FAULT_TIMEOUT,
    FAULT_SENSOR_ERROR
} VoltCareFault_t;

typedef struct {
    VoltCareState_t state;
    VoltCareFault_t fault;
    bool battery_present;
    bool fast_mode;
    float voltage_v;
    float current_a;
    float temp_c;
    float soc_percent;
    uint32_t elapsed_time_s;
    uint32_t remaining_time_s;
} VoltCareTelemetry_t;

/* Interface de Hardware (HAL/BSP) injetada na inicialização */
typedef struct {
    bool (*read_pack_present)(void);
    bool (*read_fast_mode)(void);
    void (*set_charge_output)(bool enable, bool fast_mode);
    void (*set_buzzer)(bool enable);
    void (*read_sensors)(float *voltage_v, float *current_a, float *temp_c);
} VoltCare_HAL_t;

void VoltCare_Init(const BatteryProfile_t *profile, const VoltCare_HAL_t *hal);
const VoltCare_HAL_t* VoltCare_GetHAL(void);
void VoltCare_UpdateSafetyAndFSM(VoltCareTelemetry_t *data, float dt_s);
const char* VoltCare_GetStateString(VoltCareState_t state);
const char* VoltCare_GetFaultString(VoltCareFault_t fault);

#endif /* INC_VOLTCARE_FSM_H_ */
