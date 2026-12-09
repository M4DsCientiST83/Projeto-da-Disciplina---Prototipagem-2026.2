#include "ina219.h"
#include <stddef.h>

static bool INA219_WriteRegister(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, uint8_t reg, uint16_t value) {
    uint8_t buf[3];
    buf[0] = reg;
    buf[1] = (uint8_t)((value >> 8) & 0xFFU);
    buf[2] = (uint8_t)(value & 0xFFU);
    return (HAL_I2C_Master_Transmit(hi2c, dev_addr, buf, 3, 20) == HAL_OK);
}

static bool INA219_ReadRegister(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, uint8_t reg, uint16_t *value) {
    uint8_t buf[2];
    if (HAL_I2C_Master_Transmit(hi2c, dev_addr, &reg, 1, 20) != HAL_OK) {
        return false;
    }
    if (HAL_I2C_Master_Receive(hi2c, dev_addr, buf, 2, 20) != HAL_OK) {
        return false;
    }
    *value = ((uint16_t)buf[0] << 8) | (uint16_t)buf[1];
    return true;
}

bool INA219_Init(I2C_HandleTypeDef *hi2c, uint16_t dev_addr) {
    if (hi2c == NULL) return false;

    /* Reset suave seguido da calibração e configuração */
    if (!INA219_WriteRegister(hi2c, dev_addr, INA219_REG_CONFIG, 0x8000U)) {
        return false;
    }
    HAL_Delay(2);

    if (!INA219_WriteRegister(hi2c, dev_addr, INA219_REG_CALIBRATION, INA219_CALIBRATION_VAL)) {
        return false;
    }
    return INA219_WriteRegister(hi2c, dev_addr, INA219_REG_CONFIG, INA219_CONFIG_16V_16AVG);
}

bool INA219_ReadBusVoltage(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, float *voltage_v) {
    if (hi2c == NULL || voltage_v == NULL) return false;

    uint16_t raw_bus = 0;
    if (!INA219_ReadRegister(hi2c, dev_addr, INA219_REG_BUS_VOLTAGE, &raw_bus)) {
        return false;
    }

    /* Bit 0 = OVF (Overflow). Bits [15:3] contêm a tensão do barramento (4 mV/LSB) */
    if (raw_bus & 0x0001U) {
        return false;
    }

    uint16_t shifted = (raw_bus >> 3);
    *voltage_v = (float)shifted * INA219_BUS_VOLTAGE_LSB_V;
    return true;
}

bool INA219_ReadCurrent(I2C_HandleTypeDef *hi2c, uint16_t dev_addr, float *current_a) {
    if (hi2c == NULL || current_a == NULL) return false;

    /* Garante que o registrador de calibração não foi perdido por brown-out */
    uint16_t raw_cur = 0;
    if (!INA219_ReadRegister(hi2c, dev_addr, INA219_REG_CURRENT, &raw_cur)) {
        return false;
    }

    int16_t signed_cur = (int16_t)raw_cur;
    *current_a = (float)signed_cur * INA219_CURRENT_LSB_A;
    return true;
}

bool INA219_DecodeBusVoltage(uint16_t raw_bus, float *voltage_v) {
    if (voltage_v == NULL || (raw_bus & 0x0001U)) return false;
    *voltage_v = (float)(raw_bus >> 3) * INA219_BUS_VOLTAGE_LSB_V;
    return true;
}

float INA219_DecodeCurrent(uint16_t raw_cur) {
    return (float)((int16_t)raw_cur) * INA219_CURRENT_LSB_A;
}
