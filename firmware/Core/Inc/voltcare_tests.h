#ifndef INC_VOLTCARE_TESTS_H_
#define INC_VOLTCARE_TESTS_H_

#include "voltcare_fsm.h"

/* Executa os testes unitários isolados de cada task/módulo com hardware mockado */
void VoltCare_RunUnitTests(void);

/* Executa os testes integrados com as 3 tasks FreeRTOS concorrendo em tempo real */
void VoltCare_RunIntegrationTests(const VoltCare_HAL_t *restore_hal);

#endif /* INC_VOLTCARE_TESTS_H_ */
