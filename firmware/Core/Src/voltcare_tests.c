#include "voltcare_tests.h"
#include "main.h"
#include "cmsis_os.h"
#include <stdio.h>
#include <math.h>
#include <stdbool.h>
#include "sensors_ntc.h"
#include "ina219.h"
#include "oled_nhd0420.h"
#include <string.h>

extern VoltCareTelemetry_t g_telemetry;
extern osMutexId_t dataMutexHandle;
extern osMutexId_t i2c1MutexHandle;

/* =========================================================================
 * HARDWARE MOCKADO (SPIES) EXCLUSIVO DA SUÍTE DE TESTES
 * ========================================================================= */
static bool mock_pack_present = false;
static bool mock_fast_mode    = false;
static bool mock_chg_enabled  = false;
static bool mock_fast_enabled = false;
static bool mock_buzzer_on    = false;

static float mock_voltage_v = 0.0f;
static float mock_current_a = 0.0f;
static float mock_temp_c    = 25.0f;

static void Mock_ReadSensors(float *voltage_v, float *current_a, float *temp_c) {
    if (voltage_v != NULL) *voltage_v = mock_voltage_v;
    if (current_a != NULL) *current_a = mock_current_a;
    if (temp_c    != NULL) *temp_c    = mock_temp_c;
}

static bool Mock_ReadPackPresent(void) { return mock_pack_present; }
static bool Mock_ReadFastMode(void)    { return mock_fast_mode; }

static void Mock_SetChargeOutput(bool enable, bool fast_mode) {
    mock_chg_enabled  = enable;
    mock_fast_enabled = enable ? fast_mode : false;
}

static void Mock_SetBuzzer(bool enable) {
    mock_buzzer_on = enable;
}

static void Mock_ResetAll(void) {
    mock_pack_present = false;
    mock_fast_mode    = false;
    mock_chg_enabled  = false;
    mock_fast_enabled = false;
    mock_buzzer_on    = false;
    mock_voltage_v    = 0.0f;
    mock_current_a    = 0.0f;
    mock_temp_c       = 25.0f;
}

static const VoltCare_HAL_t MOCK_HAL = {
    .read_pack_present = Mock_ReadPackPresent,
    .read_fast_mode    = Mock_ReadFastMode,
    .set_charge_output = Mock_SetChargeOutput,
    .set_buzzer        = Mock_SetBuzzer,
    .read_sensors      = Mock_ReadSensors
};

static void PrintTestResult(const char *test_id, const char *desc, bool passed) {
    printf("[%06lu ms] %-8s | %-44s | %s\r\n",
           HAL_GetTick(), test_id, desc, passed ? "PASS" : "FAIL");
}

/* =========================================================================
 * 1. TESTES UNITÁRIOS ISOLADOS POR TASK / MÓDULO
 * ========================================================================= */
void VoltCare_RunUnitTests(void) {
    printf("\r\n===========================================================================\r\n");
    printf(" SUITE DE TESTES UNITARIOS ISOLADOS - FIRMWARE VOLTCARE (STM32F411CEU6)\r\n");
    printf("===========================================================================\r\n");

    VoltCareTelemetry_t sim = {0};

    /* UT-01: TaskSafety - Estado inicial seguro sem bateria (RF01 / RNF03) */
    Mock_ResetAll();
    VoltCare_Init(&PROFILE_LEGO_EV3_45501, &MOCK_HAL);
    sim.state = STATE_AGUARDANDO;
    VoltCare_UpdateSafetyAndFSM(&sim, 0.05f);
    bool ut01 = (!mock_chg_enabled) && (!mock_fast_enabled) && (!mock_buzzer_on);
    PrintTestResult("UT-01", "TaskSafety: Saidas desligadas em repouso", ut01);

    /* UT-02: TaskSafety - Corte de sobretensao OVP > 8.50V (RF12 / RNF04) */
    Mock_ResetAll();
    VoltCare_Init(&PROFILE_LEGO_EV3_45501, &MOCK_HAL);
    mock_pack_present = true;
    sim.state     = STATE_CARREGANDO;
    sim.voltage_v = 8.55f;
    sim.current_a = 0.60f;
    sim.temp_c    = 28.0f;
    VoltCare_UpdateSafetyAndFSM(&sim, 0.05f);
    bool ut02 = (sim.state == STATE_ERRO) &&
                (sim.fault == FAULT_OVERVOLTAGE) &&
                (!mock_chg_enabled) && (mock_buzzer_on);
    PrintTestResult("UT-02", "TaskSafety: Corte OVP (>8.50V) e buzzer", ut02);

    /* UT-03: TaskSafety - Corte termico OTP > 45.0C (RF11 / RNF04) */
    Mock_ResetAll();
    VoltCare_Init(&PROFILE_LEGO_EV3_45501, &MOCK_HAL);
    mock_pack_present = true;
    sim.state     = STATE_CARREGANDO;
    sim.fault     = FAULT_NONE;
    sim.voltage_v = 7.80f;
    sim.current_a = 0.60f;
    sim.temp_c    = 46.2f;
    VoltCare_UpdateSafetyAndFSM(&sim, 0.05f);
    bool ut03 = (sim.state == STATE_ERRO) &&
                (sim.fault == FAULT_OVERTEMP) &&
                (!mock_chg_enabled) && (mock_buzzer_on);
    PrintTestResult("UT-03", "TaskSafety: Corte termico OTP (>45.0C)", ut03);

    /* UT-04: TaskSensors - Integracao Coulombimetrica e SoC (RF05 / RF06) */
    Mock_ResetAll();
    VoltCare_Init(&PROFILE_LEGO_EV3_45501, &MOCK_HAL);
    mock_pack_present = true;
    sim.state     = STATE_CARREGANDO;
    sim.fault     = FAULT_NONE;
    sim.voltage_v = 7.60f;
    sim.current_a = 1.025f; // 1.025A * 1h = 1.025Ah (50% de 2.05Ah)
    sim.temp_c    = 25.0f;
    VoltCare_UpdateSafetyAndFSM(&sim, 3600.0f);
    bool ut04 = (fabsf(sim.soc_percent - 50.0f) < 0.5f) && (sim.remaining_time_s == 3600U);
    PrintTestResult("UT-04", "TaskSensors: Calculo SoC (50%) e ETA (1h)", ut04);

    /* UT-05: TaskDisplay - Formatacao de strings de estado e falha (RF10 / RF13) */
    bool ut05 = (VoltCare_GetStateString(STATE_CARREGANDO)[0] == 'C') &&
                (VoltCare_GetFaultString(FAULT_OVERTEMP)[0] == 'S');
    PrintTestResult("UT-05", "TaskDisplay: Strings PT-BR de estado/falha", ut05);

    /* UT-06: Driver NTC 103AT-2 - Ponto medio 25.0C (ADC=2048) e falha de cabo aberto */
	float temp_mid = 0.0f, temp_err = 0.0f;
	bool ntc_valid = NTC_ConvertToCelsius(2048U, &temp_mid);
	bool ntc_open  = NTC_ConvertToCelsius(4090U, &temp_err); // Circuito aberto (>4055)
	bool ut06 = ntc_valid && (fabsf(temp_mid - 25.0f) < 0.2f) && (!ntc_open);
	PrintTestResult("UT-06", "Driver NTC: Curva Beta (25.0C) e Open-Wire", ut06);

	/* UT-07: Driver INA219B - Decodificacao registradores Bus (7.40V) e Current (1.20A) */
	// Bus = 7.40V / 0.004V = 1850 -> deslocado << 3 = 14800 (0x39D0)
	// Current = 1.20A / 0.00005A = 24000 (0x5DC0)
	float dec_v = 0.0f;
	bool bus_ok = INA219_DecodeBusVoltage((1850U << 3), &dec_v);
	float dec_i = INA219_DecodeCurrent(24000U);
	bool ut07 = bus_ok && (fabsf(dec_v - 7.40f) < 0.01f) && (fabsf(dec_i - 1.20f) < 0.01f);
	PrintTestResult("UT-07", "Driver INA219: Regs Bus (7.40V) e I (1.20A)", ut07);

	/* UT-08: Driver OLED US2066 - Renderizacao buffer 4x20 caracteres em PT-BR */
	VoltCareTelemetry_t disp_sim = {
		.state = STATE_CARREGANDO,
		.fault = FAULT_NONE,
		.fast_mode = true,
		.voltage_v = 7.85f,
		.current_a = 1.20f,
		.temp_c = 28.4f,
		.soc_percent = 64.0f,
		.remaining_time_s = 2520U // 00:42
	};
	char oled_buf[OLED_ROWS][OLED_COLS + 1];
	bool fmt_ok = OLED_FormatLines(&disp_sim, oled_buf);
	bool ut08 = fmt_ok &&
				(strlen(oled_buf[0]) == 20U) &&
				(strncmp(oled_buf[0], "VOLTCARE  [RAPIDO]", 18) == 0) &&
				(strncmp(oled_buf[2], "7.85V 1.20A  28.4C", 18) == 0) &&
				(strncmp(oled_buf[3], "SoC: 64%  ETA:00:42", 19) == 0);
	PrintTestResult("UT-08", "Driver OLED: Layout 4x20 chars PT-BR", ut08);
}

/* =========================================================================
 * 2. TESTES INTEGRADOS ENTRE TASKS (CONCORRÊNCIA REAL FREERTOS + MUTEX)
 * ========================================================================= */
void VoltCare_RunIntegrationTests(const VoltCare_HAL_t *restore_hal) {
    printf("\r\n===========================================================================\r\n");
    printf(" SUITE DE TESTES INTEGRADOS ENTRE TASKS (CONCORRENCIA FREERTOS + MUTEX)\r\n");
    printf("===========================================================================\r\n");

    /* IT-01: Sincronizacao via Mutexes (dataMutex + i2c1Mutex) sem deadlock */
    bool m1 = (osMutexAcquire(dataMutexHandle, 50) == osOK);
    bool m2 = (osMutexAcquire(i2c1MutexHandle, 50) == osOK);
    if (m2) osMutexRelease(i2c1MutexHandle);
    if (m1) osMutexRelease(dataMutexHandle);
    PrintTestResult("IT-01", "RTOS Sync: Aquisicao/liberacao Mutexes", (m1 && m2));

    /* Prepara ambiente com HAL mockado para as tasks executarem concorrentemente */
    Mock_ResetAll();
    if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
        VoltCare_Init(&PROFILE_LEGO_EV3_45501, &MOCK_HAL);
        g_telemetry.state = STATE_AGUARDANDO;
        g_telemetry.fault = FAULT_NONE;
        g_telemetry.voltage_v = 0.0f;
        g_telemetry.current_a = 0.0f;
        g_telemetry.temp_c    = 25.0f;
        g_telemetry.soc_percent = 0.0f;
        osMutexRelease(dataMutexHandle);
    }
    osDelay(120); // Deixa TaskSafety, TaskSensors e TaskDisplay rodarem ciclos reais

    /* IT-02-A: Verifica repouso inicial gerenciado pela TaskSafety */
    if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
        printf("[%06lu ms] IT-02-A  | Estado=%-18s | V=%.2fV | I=%.2fA | T=%.1fC | SoC=%.1f%%\r\n",
               HAL_GetTick(), VoltCare_GetStateString(g_telemetry.state),
               g_telemetry.voltage_v, g_telemetry.current_a, g_telemetry.temp_c, g_telemetry.soc_percent);
        osMutexRelease(dataMutexHandle);
    }

    /* IT-02-B: Injeta bateria EV3 e modo rapido (1.20A) enquanto tasks concorrem */
	if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
		mock_voltage_v        = 7.40f;
		mock_current_a        = 1.20f;
		mock_temp_c           = 27.5f;
		g_telemetry.voltage_v = 7.40f;
		g_telemetry.current_a = 1.20f;
		g_telemetry.temp_c    = 27.5f;
		mock_fast_mode        = true;
		mock_pack_present     = true;
		osMutexRelease(dataMutexHandle);
	}
    osDelay(150); // Aguarda TaskSafety detectar e acionar carga rapida

    VoltCareState_t st_b = STATE_AGUARDANDO;
    if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
        st_b = g_telemetry.state;
        printf("[%06lu ms] IT-02-B  | Estado=%-18s | V=%.2fV | I=%.2fA | T=%.1fC | SoC=%.1f%%\r\n",
               HAL_GetTick(), VoltCare_GetStateString(g_telemetry.state),
               g_telemetry.voltage_v, g_telemetry.current_a, g_telemetry.temp_c, g_telemetry.soc_percent);
        osMutexRelease(dataMutexHandle);
    }

    /* IT-02-C: Simula fase CV atingida (8.38V e corrente de cauda 0.09A <= 0.11A por >3s) */
	if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
		mock_voltage_v        = 8.38f;
		mock_current_a        = 0.09f;
		g_telemetry.voltage_v = 8.38f;
		g_telemetry.current_a = 0.09f;
		osMutexRelease(dataMutexHandle);
	}
    osDelay(3300); // Deixa TaskSafety executar em tempo real por 3.3s para validar timer de fim de carga

    VoltCareState_t st_c = STATE_AGUARDANDO;
    if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
        st_c = g_telemetry.state;
        printf("[%06lu ms] IT-02-C  | Estado=%-18s | V=%.2fV | I=%.2fA | T=%.1fC | SoC=%.1f%%\r\n",
               HAL_GetTick(), VoltCare_GetStateString(g_telemetry.state),
               g_telemetry.voltage_v, g_telemetry.current_a, g_telemetry.temp_c, g_telemetry.soc_percent);
        osMutexRelease(dataMutexHandle);
    }
    PrintTestResult("IT-02", "Fluxo Tempo Real CC->CV->Completa (RF08)",
                    (st_b == STATE_CARREGANDO) && (st_c == STATE_COMPLETA) && (!mock_chg_enabled));

    /* IT-03: Injecao de pico termico durante carga + Latencia de corte + Reset seguro (RF15) */
	uint32_t t_start = 0;
	if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
		mock_voltage_v        = 7.90f;
		mock_current_a        = 0.60f;
		mock_temp_c           = 47.0f; // Pico termico > 45.0 C
		g_telemetry.state     = STATE_CARREGANDO;
		g_telemetry.voltage_v = 7.90f;
		g_telemetry.current_a = 0.60f;
		g_telemetry.temp_c    = 47.0f;
		t_start = HAL_GetTick();
		osMutexRelease(dataMutexHandle);
	}
    osDelay(120); // Aguarda TaskSafety (ciclo de 50 ms) atuar

    uint32_t t_cut = HAL_GetTick() - t_start;
    bool fault_ok = false;
    if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
        fault_ok = (g_telemetry.state == STATE_ERRO) &&
                   (g_telemetry.fault == FAULT_OVERTEMP) &&
                   (!mock_chg_enabled) && (mock_buzzer_on) && (t_cut < 1000U);
        printf("[%06lu ms] IT-03-A  | Falha=%s | Latencia=%lu ms (<1000ms) | Buzzer=ON\r\n",
               HAL_GetTick(), VoltCare_GetFaultString(g_telemetry.fault), t_cut);
        osMutexRelease(dataMutexHandle);
    }

    /* Remove bateria para validar reinicio seguro (RF15) */
    mock_pack_present = false;
    osDelay(120);

    bool reset_ok = false;
    if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
        reset_ok = (g_telemetry.state == STATE_AGUARDANDO) && (!mock_buzzer_on);
        osMutexRelease(dataMutexHandle);
    }
    PrintTestResult("IT-03", "Corte termico <1s e reinicio seguro (RF15)", (fault_ok && reset_ok));

    /* Restaura o hardware real da placa Black Pill ao concluir os testes */
    if (osMutexAcquire(dataMutexHandle, 50) == osOK) {
        VoltCare_Init(&PROFILE_LEGO_EV3_45501, restore_hal);
        g_telemetry.state = STATE_AGUARDANDO;
        g_telemetry.fault = FAULT_NONE;
        osMutexRelease(dataMutexHandle);
    }

    printf("===========================================================================\r\n");
    printf(" FIM DA SUITE DE VERIFICACAO - HARDWARE REAL RESTAURADO (BOARD_HAL)\r\n");
    printf("===========================================================================\r\n\r\n");
}
