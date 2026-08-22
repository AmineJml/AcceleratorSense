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
extern "C"{
	#include "main.h"
	#include "i2c.h"
	#include "usart.h"
	#include "gpio.h"

	#include <stdio.h>
	#include <string.h>
	#include <stdarg.h>
}

#include "edge-impulse-sdk/classifier/ei_run_classifier.h"

using namespace ei;

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
static float features_buffer[EI_CLASSIFIER_RAW_SAMPLE_COUNT * EI_CLASSIFIER_RAW_SAMPLES_PER_FRAME];

int get_feature_data(size_t offset, size_t length, float *out_ptr) {
    memcpy(out_ptr, features_buffer + offset, length * sizeof(float));
    return 0;
}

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

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void vprint(const char *fmt, va_list argp)
{
    char string[200];
    if(0 < vsprintf(string, fmt, argp)) // build string
    {
        HAL_UART_Transmit(&huart2, (uint8_t*)string, strlen(string), 1000); // send message via UART
    }
}

void ei_printf(const char *format, ...) {
    va_list myargs;
    va_start(myargs, format);
    vprint(format, myargs);
    va_end(myargs);
}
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
  MX_I2C1_Init();
  MX_USART2_UART_Init();


  /* USER CODE BEGIN 2 */

    // Boot confirmation
    char boot_msg[] = "\r\n--- ACCELSENSE BOOT OK ---\r\n";
    HAL_UART_Transmit(&huart2, (uint8_t*)boot_msg, strlen(boot_msg), 1000);

    // Wake up Accelerometer
    uint8_t wake_data = 0x00;
    HAL_I2C_Mem_Write(&hi2c1, 0x68 << 1, 0x6B, 1, &wake_data, 1, 100);

    // Set accelerometer to ±4g range
    uint8_t accel_config = 0x08;
    HAL_I2C_Mem_Write(&hi2c1, 0x68 << 1, 0x1C, 1, &accel_config, 1, 100);

    char ready_msg[] = "MPU6050 configured (Continuous Sliding Buffer)\r\n";
    HAL_UART_Transmit(&huart2, (uint8_t*)ready_msg, strlen(ready_msg), 1000);

    ei_printf("RAW_SAMPLE_COUNT: %d, PER_FRAME: %d, DSP_INPUT: %d\r\n",
              EI_CLASSIFIER_RAW_SAMPLE_COUNT,
              EI_CLASSIFIER_RAW_SAMPLES_PER_FRAME,
              EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE);

    const char *labels[] = { "idle", "moving", "shaking", "tapping" };
    int last_class = -1;

    signal_t signal;
    signal.total_length = EI_CLASSIFIER_RAW_SAMPLE_COUNT * EI_CLASSIFIER_RAW_SAMPLES_PER_FRAME;
    signal.get_data = &get_feature_data;

    // Clear buffer initial state
    memset(features_buffer, 0, sizeof(features_buffer));

    uint32_t last_sample_time = HAL_GetTick();
    uint32_t samples_since_last_inference = 0;

    /* USER CODE END 2 */

    /* Infinite loop */
    /* USER CODE BEGIN WHILE */
    while (1)
{
	// 100 Hz sampling tick (every 10 ms)
	if (HAL_GetTick() - last_sample_time >= 10)
	{
		last_sample_time = HAL_GetTick();

		uint8_t accel_data[6];
		if (HAL_I2C_Mem_Read(&hi2c1, 0x68 << 1, 0x3B, 1, accel_data, 6, 10) == HAL_OK)
		{
			int16_t AccX = (int16_t)((accel_data[0] << 8) | accel_data[1]);
			int16_t AccY = (int16_t)((accel_data[2] << 8) | accel_data[3]);
			int16_t AccZ = (int16_t)((accel_data[4] << 8) | accel_data[5]);

			// FIFO Shift: Move array back by 3 floats (discard oldest sample)
			memmove(&features_buffer[0],
					&features_buffer[3],
					(EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 3) * sizeof(float));

			// Append newest accelerometer reading at the tail of the buffer
			features_buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 3] = (AccX / 8192.0f) * 9.80665f;
			features_buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 2] = (AccY / 8192.0f) * 9.80665f;
			features_buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 1] = (AccZ / 8192.0f) * 9.80665f;

			samples_since_last_inference++;
		}

		// Trigger inference every 10 new samples (100 ms stride)
		if (samples_since_last_inference >= 10)
		{
			samples_since_last_inference = 0;

			ei_impulse_result_t result = { 0 };
			run_classifier(&signal, &result, false);

			// Find winner class above 70% confidence threshold
			int max_idx = -1;
			float max_val = 0.70f;

			for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++) {
				if (result.classification[ix].value > max_val) {
					max_val = result.classification[ix].value;
					max_idx = ix;
				}
			}

			// Determine current winning state
		    const char* current_state = (max_idx != -1) ? result.classification[max_idx].label : "Uncertain";

		    // Format: State: idle      | Predictions -> idle:    0.91  moving:  0.09  shaking: 0.00  tapping: 0.00
		    ei_printf("State: %-10s | Predictions -> ", current_state);
		    for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++) {
		    	  ei_printf("%-8s: %.2f  ", result.classification[ix].label, result.classification[ix].value);
		    }
		    ei_printf("\r\n");
		}
	}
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
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 10;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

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
