/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "battery_profiles.h"
#include "voltcare_fsm.h"
#include "voltcare_tests.h"
#include "sensors_ntc.h"
#include "ina219.h"
#include "oled_nhd0420.h"
#include <stdio.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;

UART_HandleTypeDef huart1;

WWDG_HandleTypeDef hwwdg;

/* Definitions for TaskSafety */
osThreadId_t TaskSafetyHandle;
const osThreadAttr_t TaskSafety_attributes = {
  .name = "TaskSafety",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for TaskSensors */
osThreadId_t TaskSensorsHandle;
const osThreadAttr_t TaskSensors_attributes = {
  .name = "TaskSensors",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for TaskDisplay */
osThreadId_t TaskDisplayHandle;
const osThreadAttr_t TaskDisplay_attributes = {
  .name = "TaskDisplay",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal,
};
/* Definitions for i2c1Mutex */
osMutexId_t i2c1MutexHandle;
const osMutexAttr_t i2c1Mutex_attributes = {
  .name = "i2c1Mutex"
};
/* Definitions for dataMutex */
osMutexId_t dataMutexHandle;
const osMutexAttr_t dataMutex_attributes = {
  .name = "dataMutex"
};
/* USER CODE BEGIN PV */
VoltCareTelemetry_t g_telemetry = {
    .state = STATE_AGUARDANDO,
    .fault = FAULT_NONE,
    .temp_c = 25.0f
};

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_WWDG_Init(void);
static void MX_USART1_UART_Init(void);
void TaskSafety_fun(void *argument);
void TaskSensors_fun(void *argument);
void TaskDisplay_fun(void *argument);

/* USER CODE BEGIN PFP */
void TestRunner_fun(void *argument);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
int __io_putchar(int ch) {
    HAL_WWDG_Refresh(&hwwdg);
    uint8_t c = (uint8_t)ch;
    HAL_UART_Transmit(&huart1, &c, 1, 10);
    return ch;
}
static bool Board_ReadPackPresent(void) {
    return (HAL_GPIO_ReadPin(PACK_ID_GPIO_Port, PACK_ID_Pin) == GPIO_PIN_RESET);
}
static bool Board_ReadFastMode(void) {
    return (HAL_GPIO_ReadPin(MODE_N_GPIO_Port, MODE_N_Pin) == GPIO_PIN_RESET);
}
static void Board_SetChargeOutput(bool enable, bool fast_mode) {
    if (!enable) {
        HAL_GPIO_WritePin(CHG_EN_GPIO_Port, CHG_EN_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(FAST_EN_GPIO_Port, FAST_EN_Pin, GPIO_PIN_RESET);
    } else {
        HAL_GPIO_WritePin(FAST_EN_GPIO_Port, FAST_EN_Pin, fast_mode ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(CHG_EN_GPIO_Port, CHG_EN_Pin, GPIO_PIN_SET);
    }
}
static void Board_SetBuzzer(bool enable) {
    HAL_GPIO_WritePin(BUZZ_EN_GPIO_Port, BUZZ_EN_Pin, enable ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void Board_ReadSensors(float *voltage_v, float *current_a, float *temp_c) {
    float val = 0.0f;

    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
        if (NTC_ConvertToCelsius(HAL_ADC_GetValue(&hadc1), &val) && temp_c != NULL) {
            *temp_c = val;
        }
    }

    if (osMutexAcquire(i2c1MutexHandle, 50) == osOK) {
        if (INA219_ReadBusVoltage(&hi2c1, INA219_I2C_ADDR_DEFAULT, &val) && voltage_v != NULL) {
            *voltage_v = val;
        }
        if (INA219_ReadCurrent(&hi2c1, INA219_I2C_ADDR_DEFAULT, &val) && current_a != NULL) {
            *current_a = val;
        }
        osMutexRelease(i2c1MutexHandle);
    }
}

static const VoltCare_HAL_t BOARD_HAL = {
    .read_pack_present = Board_ReadPackPresent,
    .read_fast_mode    = Board_ReadFastMode,
    .set_charge_output = Board_SetChargeOutput,
    .set_buzzer        = Board_SetBuzzer,
    .read_sensors      = Board_ReadSensors
};
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  //MX_WWDG_Init();
  MX_USART1_UART_Init();
  if (!INA219_Init(&hi2c1, INA219_I2C_ADDR_DEFAULT)) {
      printf("[AVISO] INA219B nao detectado no I2C1 (modo bancada/simulacao)\r\n");
  }
  if (!OLED_Init(&hi2c1, US2066_I2C_ADDR_DEFAULT)) {
      printf("[AVISO] OLED NHD-0420CW nao detectado no I2C1\r\n");
  }
  /* USER CODE BEGIN 2 */
  VoltCare_Init(&PROFILE_LEGO_EV3_45501, &BOARD_HAL);
  printf("\r\n[BOOT] STM32F411 Inicializado. Iniciando FreeRTOS...\r\n");
  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();
  /* Create the mutex(es) */
  /* creation of i2c1Mutex */
  i2c1MutexHandle = osMutexNew(&i2c1Mutex_attributes);

  /* creation of dataMutex */
  dataMutexHandle = osMutexNew(&dataMutex_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of TaskSafety */
  TaskSafetyHandle = osThreadNew(TaskSafety_fun, NULL, &TaskSafety_attributes);

  /* creation of TaskSensors */
  TaskSensorsHandle = osThreadNew(TaskSensors_fun, NULL, &TaskSensors_attributes);

  /* creation of TaskDisplay */
  TaskDisplayHandle = osThreadNew(TaskDisplay_fun, NULL, &TaskDisplay_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
    const osThreadAttr_t TestRunner_attributes = {
      .name = "TestRunner",
      .stack_size = 512 * 4,
      .priority = (osPriority_t) osPriorityLow,
    };
    if (osThreadNew(TestRunner_fun, NULL, &TestRunner_attributes) == NULL) {
      printf("[ERRO] Falha ao alocar stack da TestRunner!\r\n");
    }
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_2;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_3CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 400000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief WWDG Initialization Function
  * @param None
  * @retval None
  */
static void MX_WWDG_Init(void)
{

  /* USER CODE BEGIN WWDG_Init 0 */

  /* USER CODE END WWDG_Init 0 */

  /* USER CODE BEGIN WWDG_Init 1 */

  /* USER CODE END WWDG_Init 1 */
  hwwdg.Instance = WWDG;
  hwwdg.Init.Prescaler = WWDG_PRESCALER_8;
  hwwdg.Init.Window = 127;
  hwwdg.Init.Counter = 127;
  hwwdg.Init.EWIMode = WWDG_EWI_DISABLE;
  if (HAL_WWDG_Init(&hwwdg) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN WWDG_Init 2 */

  /* USER CODE END WWDG_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(OLED_RST_GPIO_Port, OLED_RST_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, CHG_EN_Pin|FAST_EN_Pin|BUZZ_EN_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : PACK_ID_Pin MODE_N_Pin */
  GPIO_InitStruct.Pin = PACK_ID_Pin|MODE_N_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : OLED_RST_Pin */
  GPIO_InitStruct.Pin = OLED_RST_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(OLED_RST_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : CHG_EN_Pin FAST_EN_Pin BUZZ_EN_Pin */
  GPIO_InitStruct.Pin = CHG_EN_Pin|FAST_EN_Pin|BUZZ_EN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void TestRunner_fun(void *argument)
{
  osDelay(2000); // 2 segundos para você clicar em Start Trace no SWV
  VoltCare_RunUnitTests();
  VoltCare_RunIntegrationTests(&BOARD_HAL);
  osThreadExit();
}

/* USER CODE END 4 */

/* USER CODE BEGIN Header_TaskSafety_fun */
/**
  * @brief  Function implementing the TaskSafety thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_TaskSafety_fun */
void TaskSafety_fun(void *argument)
{
  /* USER CODE BEGIN 5 */
  uint32_t ms_tick = 0;
  for(;;)
  {
	if (osMutexAcquire(dataMutexHandle, 20) == osOK) {
		VoltCare_UpdateSafetyAndFSM(&g_telemetry, 0.05f);
		if (g_telemetry.state == STATE_CARREGANDO) {
			ms_tick += 50;
			if (ms_tick >= 1000) {
				g_telemetry.elapsed_time_s++;
				ms_tick = 0;
			}
		} else {
			ms_tick = 0;
		}
		osMutexRelease(dataMutexHandle);
	}

	HAL_WWDG_Refresh(&hwwdg); // Mantém o sistema vivo apenas se TaskSafety não travar
	osDelay(50);
  }
  /* USER CODE END 5 */
}

/* USER CODE BEGIN Header_TaskSensors_fun */
/**
* @brief Function implementing the TaskSensors thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_TaskSensors_fun */
void TaskSensors_fun(void *argument)
{
   /* USER CODE BEGIN TaskSensors_fun */
  for(;;)
  {
    const VoltCare_HAL_t *hal = VoltCare_GetHAL();
    float v = 0.0f, i = 0.0f, t = 0.0f;

    if (osMutexAcquire(dataMutexHandle, 20) == osOK) {
        v = g_telemetry.voltage_v;
        i = g_telemetry.current_a;
        t = g_telemetry.temp_c;
        osMutexRelease(dataMutexHandle);
    }

    if (hal != NULL && hal->read_sensors != NULL) {
        hal->read_sensors(&v, &i, &t);
    }

    if (osMutexAcquire(dataMutexHandle, 20) == osOK) {
        g_telemetry.voltage_v = v;
        g_telemetry.current_a = i;
        g_telemetry.temp_c    = t;
        osMutexRelease(dataMutexHandle);
    }
    osDelay(200);
  }
  /* USER CODE END TaskSensors_fun */
}

/* USER CODE BEGIN Header_TaskDisplay_fun */
/**
* @brief Function implementing the TaskDisplay thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_TaskDisplay_fun */
void TaskDisplay_fun(void *argument)
{
  /* USER CODE BEGIN TaskDisplay_fun */
  VoltCareTelemetry_t snapshot;
  for(;;)
  {
    if (osMutexAcquire(dataMutexHandle, 20) == osOK) {
        snapshot = g_telemetry;
        osMutexRelease(dataMutexHandle);
    }

    if (osMutexAcquire(i2c1MutexHandle, 100) == osOK) {
        OLED_RenderTelemetry(&hi2c1, US2066_I2C_ADDR_DEFAULT, &snapshot);
        osMutexRelease(i2c1MutexHandle);
    }
    osDelay(500);
  }
  /* USER CODE END TaskDisplay_fun */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM1 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM1)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
