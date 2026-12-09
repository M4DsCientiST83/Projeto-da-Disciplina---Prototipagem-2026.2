#ifndef INC_INA219_H_
#define INC_INA219_H_

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

/* Endereço I2C padrão de 7 bits deslocado para HAL (A1=GND, A0=GND -> 0x40 << 1) */
#define INA219_I2C_ADDR_DEFAULT     (0x40U << 1)

/* Mapa de Registradores do INA219B */
#define INA219_REG_CONFIG           0x00U
#define INA219_REG_SHUNT_VOLTAGE    0x01U
#define INA219_REG_BUS_VOLTAGE      0x02U
#define INA219_REG_POWER            0x03U
#define INA219_REG_CURRENT          0x04U
#define INA219_REG_CALIBRATION      0x05U

/* Constantes de calibração para Shunt = 0.1 Ohm, Vmax = 16V, Imax = 1.6A */
#define INA219_CALIBRATION_VAL      8192U     /* 0x2000 -> Current_LSB = 50 uA */
#define INA219_CURRENT_LSB_A        0.00005f  /* 50 uA por bit */
#define INA219_BUS_VOLTAGE_LSB_V    0.004f    /* 4 mV por bit (bits [15:3]) */

/* Config: 16V range (0), Gain /4 +/-160mV (2), BADC 12-bit 16x avg (0xC), SADC 12-bit 16x avg (0xC), Shunt+Bus Continuous (7) */
#define INA219_CONFIG_16V_16AVG     0x1667U

bool INA219_Init(I2C_HandleTypeDef *hi2c, uint16_t dev_addr);
bool INA219_ReadBusVoltage(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, float *voltage_v);
bool INA219_ReadCurrent(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, float *current_a);
bool INA219_DecodeBusVoltage(uint16_t raw_bus, float *voltage_v);
float INA219_DecodeCurrent(uint16_t raw_cur);

#endif /* INC_INA219_H_ */
