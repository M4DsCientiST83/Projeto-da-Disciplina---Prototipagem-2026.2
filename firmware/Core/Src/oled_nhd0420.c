#include "oled_nhd0420.h"
#include "main.h"
#include <stdio.h>
#include <string.h>

static const uint8_t ROW_OFFSETS[OLED_ROWS] = { 0x00U, 0x20U, 0x40U, 0x60U };

static bool US2066_SendCommand(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, uint8_t cmd) {
    uint8_t packet[2] = { US2066_CTRL_COMMAND, cmd };
    return (HAL_I2C_Master_Transmit(hi2c, dev_addr, packet, 2, 20) == HAL_OK);
}

bool OLED_Init(I2C_HandleTypeDef *hi2c, uint16_t dev_addr) {
    if (hi2c == NULL) return false;

    /* Pulso de Reset no pino OLED_RST (ativo em nível baixo) */
    HAL_GPIO_WritePin(OLED_RST_GPIO_Port, OLED_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(5);
    HAL_GPIO_WritePin(OLED_RST_GPIO_Port, OLED_RST_Pin, GPIO_PIN_SET);
    HAL_Delay(10);

    /* Sequência de inicialização oficial Newhaven NHD-0420CW (US2066) */
    if (!US2066_SendCommand(hi2c, dev_addr, 0x2AU)) return false; /* Function Set: N=1, RE=1 */
    US2066_SendCommand(hi2c, dev_addr, 0x71U); /* Function Selection A */
    uint8_t data_5v[2] = { US2066_CTRL_DATA, 0x00U }; /* Desabilita regulador interno (operação 3.3V) */
    HAL_I2C_Master_Transmit(hi2c, dev_addr, data_5v, 2, 20);

    US2066_SendCommand(hi2c, dev_addr, 0x28U); /* Function Set: N=1, RE=0 */
    US2066_SendCommand(hi2c, dev_addr, 0x08U); /* Display OFF */
    US2066_SendCommand(hi2c, dev_addr, 0x2AU); /* RE=1 */
    US2066_SendCommand(hi2c, dev_addr, 0x79U); /* SD=1 (OLED command set) */
    US2066_SendCommand(hi2c, dev_addr, 0xD5U); /* Display Clock Divide Ratio */
    US2066_SendCommand(hi2c, dev_addr, 0x70U);
    US2066_SendCommand(hi2c, dev_addr, 0x78U); /* SD=0 */
    US2066_SendCommand(hi2c, dev_addr, 0x09U); /* Extended Function Set: 4-line display (NW=1) */
    US2066_SendCommand(hi2c, dev_addr, 0x06U); /* Entry Mode: COM0->31, SEG99->0 */
    US2066_SendCommand(hi2c, dev_addr, 0x72U); /* Function Selection B (ROM A) */
    uint8_t rom_a[2] = { US2066_CTRL_DATA, 0x00U };
    HAL_I2C_Master_Transmit(hi2c, dev_addr, rom_a, 2, 20);

    US2066_SendCommand(hi2c, dev_addr, 0x2AU); /* RE=1 */
    US2066_SendCommand(hi2c, dev_addr, 0x79U); /* SD=1 */
    US2066_SendCommand(hi2c, dev_addr, 0xDAU); /* SEG Pins Hardware Config */
    US2066_SendCommand(hi2c, dev_addr, 0x10U);
    US2066_SendCommand(hi2c, dev_addr, 0xDCU); /* Function Selection C (VSL interno) */
    US2066_SendCommand(hi2c, dev_addr, 0x00U);
    US2066_SendCommand(hi2c, dev_addr, 0x81U); /* Contrast Control */
    US2066_SendCommand(hi2c, dev_addr, 0x7FU);
    US2066_SendCommand(hi2c, dev_addr, 0xD9U); /* Phase Length */
    US2066_SendCommand(hi2c, dev_addr, 0xF1U);
    US2066_SendCommand(hi2c, dev_addr, 0xDBU); /* VCOMH Deselect Level */
    US2066_SendCommand(hi2c, dev_addr, 0x40U);
    US2066_SendCommand(hi2c, dev_addr, 0x78U); /* SD=0 */
    US2066_SendCommand(hi2c, dev_addr, 0x28U); /* RE=0, IS=0 */

    OLED_Clear(hi2c, dev_addr);
    return US2066_SendCommand(hi2c, dev_addr, 0x0CU); /* Display ON, Cursor OFF */
}

bool OLED_Clear(I2C_HandleTypeDef *hi2c, uint16_t dev_addr) {
    if (!US2066_SendCommand(hi2c, dev_addr, 0x01U)) return false;
    HAL_Delay(2);
    return true;
}

bool OLED_WriteLine(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, uint8_t row, const char *text) {
    if (hi2c == NULL || text == NULL || row >= OLED_ROWS) return false;

    /* Posiciona cursor DDRAM no início da linha */
    if (!US2066_SendCommand(hi2c, dev_addr, (uint8_t)(0x80U | ROW_OFFSETS[row]))) {
        return false;
    }

    /* Monta pacote de 1 byte de controle + 20 caracteres preenchidos com espaço */
    uint8_t packet[OLED_COLS + 1];
    packet[0] = US2066_CTRL_DATA;
    memset(&packet[1], ' ', OLED_COLS);

    size_t len = strlen(text);
    if (len > OLED_COLS) len = OLED_COLS;
    memcpy(&packet[1], text, len);

    return (HAL_I2C_Master_Transmit(hi2c, dev_addr, packet, OLED_COLS + 1, 30) == HAL_OK);
}

bool OLED_RenderTelemetry(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, const VoltCareTelemetry_t *data) {
    if (hi2c == NULL || data == NULL) return false;

    char line[24];

    /* Linha 0: Cabeçalho e Modo de Carga */
    snprintf(line, sizeof(line), "VOLTCARE  [%s]", data->fast_mode ? "RAPIDO" : "NORMAL");
    if (!OLED_WriteLine(hi2c, dev_addr, 0, line)) return false;

    /* Linha 1: Estado da Máquina ou Descrição da Falha */
    if (data->state == STATE_ERRO) {
        snprintf(line, sizeof(line), "ERRO:%-15s", VoltCare_GetFaultString(data->fault));
    } else {
        snprintf(line, sizeof(line), "EST:%-16s", VoltCare_GetStateString(data->state));
    }
    if (!OLED_WriteLine(hi2c, dev_addr, 1, line)) return false;

    /* Linha 2: Grandezas Elétricas e Temperatura em Tempo Real */
    snprintf(line, sizeof(line), "%4.2fV %4.2fA %5.1fC",
             data->voltage_v, data->current_a, data->temp_c);
    if (!OLED_WriteLine(hi2c, dev_addr, 2, line)) return false;

    /* Linha 3: SoC e Tempo Restante (ETA) ou Instrução de Segurança */
    if (data->state == STATE_ERRO) {
        snprintf(line, sizeof(line), "REMOVA A BATERIA!   ");
    } else if (data->state == STATE_AGUARDANDO) {
        snprintf(line, sizeof(line), "INSIRA PACK EV3 2S  ");
    } else {
        uint32_t hrs = data->remaining_time_s / 3600U;
        uint32_t min = (data->remaining_time_s % 3600U) / 60U;
        snprintf(line, sizeof(line), "SoC:%3.0f%%  ETA:%02lu:%02lu",
                 data->soc_percent, hrs, min);
    }
    return OLED_WriteLine(hi2c, dev_addr, 3, line);
}

bool OLED_FormatLines(const VoltCareTelemetry_t *data, char lines[OLED_ROWS][OLED_COLS + 1]) {
    if (data == NULL || lines == NULL) return false;

    char tmp[24];

    snprintf(tmp, sizeof(tmp), "VOLTCARE  [%s]", data->fast_mode ? "RAPIDO" : "NORMAL");
    snprintf(lines[0], OLED_COLS + 1, "%-20.20s", tmp);

    if (data->state == STATE_ERRO) {
        snprintf(tmp, sizeof(tmp), "ERRO:%-15s", VoltCare_GetFaultString(data->fault));
    } else {
        snprintf(tmp, sizeof(tmp), "EST:%-16s", VoltCare_GetStateString(data->state));
    }
    snprintf(lines[1], OLED_COLS + 1, "%-20.20s", tmp);

    snprintf(tmp, sizeof(tmp), "%4.2fV %4.2fA %5.1fC",
             data->voltage_v, data->current_a, data->temp_c);
    snprintf(lines[2], OLED_COLS + 1, "%-20.20s", tmp);

    if (data->state == STATE_ERRO) {
        snprintf(lines[3], OLED_COLS + 1, "%-20.20s", "REMOVA A BATERIA!");
    } else if (data->state == STATE_AGUARDANDO) {
        snprintf(lines[3], OLED_COLS + 1, "%-20.20s", "INSIRA PACK EV3 2S");
    } else {
        uint32_t hrs = data->remaining_time_s / 3600U;
        uint32_t min = (data->remaining_time_s % 3600U) / 60U;
        snprintf(tmp, sizeof(tmp), "SoC:%3.0f%%  ETA:%02lu:%02lu",
                 data->soc_percent, hrs, min);
        snprintf(lines[3], OLED_COLS + 1, "%-20.20s", tmp);
    }
    return true;
}
