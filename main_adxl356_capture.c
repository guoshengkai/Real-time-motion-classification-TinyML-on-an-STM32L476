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
#include "adc.h"
#include "dma.h"
#include "rtc.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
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
/* ADC1 scan order must be X, Y, Z; DMA memory alignment must be halfword. */
#define AXES 3U
#define BLOCK_FRAMES 64U
#define RECORD_BLOCKS 26U
#define HALF_WORDS (BLOCK_FRAMES * AXES)
#define RECORD_FRAMES (BLOCK_FRAMES * RECORD_BLOCKS)

static uint16_t Adc1Buf[2U * HALF_WORDS] __attribute__((aligned(4)));
static uint16_t capture[RECORD_BLOCKS][HALF_WORDS];
static volatile uint32_t blocks_ready;
static volatile uint32_t first_block_ms, last_block_ms;
static volatile uint8_t capture_error;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
int _write(int file, char *ptr, int len)
{
    (void)file;
    if (len < 0 || len > 65535) return -1;
    return HAL_UART_Transmit(&huart2, (uint8_t *)ptr, (uint16_t)len, HAL_MAX_DELAY) == HAL_OK
           ? len : -1;
}

/* Called only from the ADC DMA IRQ. No formatting or serial I/O here. */
static void store_block(ADC_HandleTypeDef *hadc, uint32_t half)
{
    if (hadc != &hadc1 || blocks_ready >= RECORD_BLOCKS || capture_error) return;
    uint32_t block = blocks_ready;
    if ((block % 2U) != half) {
        capture_error = 1U;
        return;
    }
    uint32_t now = HAL_GetTick();
    if (block == 0U) first_block_ms = now;
    last_block_ms = now;
    memcpy(capture[block], &Adc1Buf[half * HALF_WORDS], sizeof(capture[block]));
    blocks_ready = block + 1U;
}

static void send_ble_time(void)
{
    RTC_TimeTypeDef time;
    RTC_DateTypeDef date;
    char text[32];
    if (HAL_RTC_GetTime(&hrtc, &time, RTC_FORMAT_BIN) != HAL_OK ||
        HAL_RTC_GetDate(&hrtc, &date, RTC_FORMAT_BIN) != HAL_OK) return;
    uint32_t ms = 1000U * (time.SecondFraction - time.SubSeconds) / (time.SecondFraction + 1U);
    int n = snprintf(text, sizeof(text), "Time: %02u:%02u:%02u.%03lu\r\n",
                     (unsigned)time.Hours, (unsigned)time.Minutes, (unsigned)time.Seconds,
                     (unsigned long)ms);
    if (n > 0 && (size_t)n < sizeof(text))
        (void)HAL_UART_Transmit(&huart1, (uint8_t *)text, (uint16_t)n, 20);
}

static void send_record(void)
{
    static const char header[] = "seq,x,y,z\r\n";
    char row[48];
    if (HAL_UART_Transmit(&huart2, (uint8_t *)header, sizeof(header) - 1U, 100) != HAL_OK)
        Error_Handler();
    for (uint32_t seq = 0; seq < RECORD_FRAMES; ++seq) {
        const uint16_t *xyz = &capture[seq / BLOCK_FRAMES][(seq % BLOCK_FRAMES) * AXES];
        int n = snprintf(row, sizeof(row), "%lu,%u,%u,%u\r\n", (unsigned long)seq,
                         (unsigned)xyz[0], (unsigned)xyz[1], (unsigned)xyz[2]);
        if (n <= 0 || (size_t)n >= sizeof(row) ||
            HAL_UART_Transmit(&huart2, (uint8_t *)row, (uint16_t)n, 100) != HAL_OK)
            Error_Handler();
    }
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
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_RTC_Init();
  /* USER CODE BEGIN 2 */
if (HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED) != HAL_OK ||
      HAL_ADC_Start_DMA(&hadc1, (uint32_t *)Adc1Buf, 2U * HALF_WORDS) != HAL_OK)
      Error_Handler();
  uint32_t announced = 0U;
/* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
if (capture_error) Error_Handler();
    uint32_t ready = blocks_ready;
    if (ready != announced) {
        announced = ready;
        send_ble_time();
    }
    if (ready == RECORD_BLOCKS) {
        if (HAL_ADC_Stop_DMA(&hadc1) != HAL_OK) Error_Handler();
        send_record();
        /* Inspect first_block_ms and last_block_ms in CubeIDE if needed.
           Reset to start a fresh recording. */
        for (;;) { __WFI(); }
    }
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

  /** Configure LSE Drive Capability
  */
  HAL_PWR_EnableBkUpAccess();
  __HAL_RCC_LSEDRIVE_CONFIG(RCC_LSEDRIVE_LOW);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSE|RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.LSEState = RCC_LSE_ON;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = 0;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_MSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 40;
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

  /** Enable MSI Auto calibration
  */
  HAL_RCCEx_EnableMSIPLLMode();
}

/* USER CODE BEGIN 4 */
void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc)
{
    store_block(hadc, 0U);
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    store_block(hadc, 1U);
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc == &hadc1) capture_error = 1U;
}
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
