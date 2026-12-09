#ifndef INC_OLED_NHD0420_H_
#define INC_OLED_NHD0420_H_

#include "stm32f4xx_hal.h"
#include "voltcare_fsm.h"
#include <stdint.h>
#include <stdbool.h>

/* Endereço I2C de 7 bits do US2066 (SA0=GND -> 0x3C << 1 = 0x78) */
#define US2066_I2C_ADDR_DEFAULT     (0x3CU << 1)

/* Bytes de controle I2C do US2066 */
#define US2066_CTRL_COMMAND         0x00U
#define US2066_CTRL_DATA            0x40U

#define OLED_COLS                   20U
#define OLED_ROWS                   4U

/**
 * @brief Executa reset por hardware (OLED_RST) e inicializa o controlador US2066 (4x20).
 */
bool OLED_Init(I2C_HandleTypeDef *hi2c, uint16_t dev_addr);

/**
 * @brief Limpa toda a DDRAM e retorna o cursor para (0,0).
 */
bool OLED_Clear(I2C_HandleTypeDef *hi2c, uint16_t dev_addr);

/**
 * @brief Escreve uma linha exata de 20 caracteres (preenche com espaços à direita).
 */
bool OLED_WriteLine(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, uint8_t row, const char *text);

/**
 * @brief Renderiza as 4 linhas da interface VoltCare em Português a partir da telemetria.
 */
bool OLED_RenderTelemetry(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, const VoltCareTelemetry_t *data);

bool OLED_FormatLines(const VoltCareTelemetry_t *data, char lines[OLED_ROWS][OLED_COLS + 1]);

#endif /* INC_OLED_NHD0420_H_ */
