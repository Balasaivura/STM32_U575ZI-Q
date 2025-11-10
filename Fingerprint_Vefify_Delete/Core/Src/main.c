/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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

UART_HandleTypeDef huart2;
UART_HandleTypeDef huart3;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void SystemPower_Config(void);
static void MX_GPIO_Init(void);
static void MX_ICACHE_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_USART3_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
 * @brief  Sends a command to the A600 and waits for a response.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  cmd_string:   The AT command to send (must end in \r\n)
 * @param  timeout:      How long to wait for the *first byte* of the response
 * @param  out_response_buffer: Buffer to store the full response
 * @param  buffer_size:  Size of the response buffer
 * @return The 1-byte response code (e.g., 0x00 for success, 0x1C for timeout)
 * Returns 0xFF on a HAL-level timeout (module never replied).
 */
uint8_t A600_Execute_Command(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug,
                             char* cmd_string, uint32_t timeout,
                             uint8_t* out_response_buffer, uint16_t buffer_size)
{
    uint8_t rx_char;
    uint16_t rx_index = 0;
    HAL_StatusTypeDef ret;

    // --- Step 1: Flush any old/junk data from the RX buffer ---
    while (HAL_UART_Receive(huart_module, &rx_char, 1, 1) == HAL_OK);

    // Clear the user's response buffer
    memset(out_response_buffer, 0, buffer_size);

    // --- Step 2: Send the new command ---
    HAL_UART_Transmit(huart_module, (uint8_t*)cmd_string, strlen(cmd_string), 100);

    // --- Step 3: Wait for the first byte with the specified timeout ---
    ret = HAL_UART_Receive(huart_module, &rx_char, 1, timeout);

    if (ret == HAL_OK)
    {
        // We got the first byte! Add it to the buffer.
        out_response_buffer[rx_index++] = rx_char;

        // --- Step 4: Loop to get the rest of the message (if any) ---
        // Use a shorter 100ms timeout between subsequent bytes.
        while (rx_index < buffer_size - 1)
        {
            ret = HAL_UART_Receive(huart_module, &rx_char, 1, 100);
            if (ret == HAL_OK)
            {
                out_response_buffer[rx_index++] = rx_char;
            }
            else if (ret == HAL_TIMEOUT)
            {
                break; // Message is complete
            }
        }

        // Return the first byte, which is always the response code
        return out_response_buffer[0];
    }
    else
    {
        // HAL_TIMEOUT, HAL_ERROR, etc.
        // Module failed to send *any* data in time.
        return 0xFF; // 0xFF is our code for "No response"
    }
}

/**
 * @brief  Scans a finger and verifies it against a *specific* user ID (1:1).
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  user_id:      The ID (0-63) you want to check against.
 * @return HAL_OK on success (it's a match), HAL_ERROR on failure (no match/error).
 */
HAL_StatusTypeDef Verify_Finger(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t user_id)
{
    char cmd[50];
    char msg[100];
    uint8_t response_buffer[512]; // Buffer to hold response
    uint8_t response_code;
    uint32_t verify_timeout = 5500; // 5.5s, must be > P1 (5s)

    // Check for valid ID
    if (user_id > 63)
    {
        HAL_UART_Transmit(huart_debug, (uint8_t*)"Error: ID must be 0-63.\r\n", 26, 100);
        return HAL_ERROR;
    }

    // --- Step 1: Send the Verify Command ---
    sprintf(msg, "Place finger to verify for ID %d...\r\n", user_id);
    HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);

    // P1=25 (5s timeout), P2=user_id
    sprintf(cmd, "AT+VERIFY+25+%d\r\n", user_id);

    response_code = A600_Execute_Command(huart_module, huart_debug, cmd, verify_timeout, response_buffer, sizeof(response_buffer));

    // --- Step 2: Process the Response ---
    if (response_code == 0x00)
    {
        // SUCCESS! It is a match for that ID.
        sprintf(msg, "Verified! This is User ID: %d\r\n", user_id);
        HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);

        return HAL_OK;
    }
    else
    {
        // FAILURE. An error occurred or it's not a match.
        if (response_code == 0x08) // 0x08 = Fingerprints do not match
        {
            HAL_UART_Transmit(huart_debug, (uint8_t*)"Verification failed: No match.\r\n", 31, 100);
        }
        else if (response_code == 0x1C) // 0x1C = Get image timed out
        {
            HAL_UART_Transmit(huart_debug, (uint8_t*)"Scan timed out, no finger detected.\r\n", 36, 100);
        }
        else
        {
            // Other error
            sprintf(msg, "Verify failed. Error Code: 0x%02X\r\n", response_code);
            HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);
        }

        return HAL_ERROR;
    }
}

/**
 * @brief  Deletes a fingerprint template from a specific ID slot.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  user_id:      The ID (0-63) you want to delete.
 * @return HAL_OK on success, HAL_ERROR on failure.
 */
HAL_StatusTypeDef Delete_Finger(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t user_id)
{
    char cmd[50];
    char msg[100];
    uint8_t response_buffer[10]; // Small buffer, response is 1 byte
    uint8_t response_code;
    uint32_t delete_timeout = 500; // This command is fast

    // Check for valid ID
    if (user_id > 63)
    {
        HAL_UART_Transmit(huart_debug, (uint8_t*)"Error: ID must be 0-63.\r\n", 26, 100);
        return HAL_ERROR;
    }

    // --- Step 1: Send the Delete Command ---
    sprintf(cmd, "AT+DEL_THE_USER+%d\r\n", user_id);

    response_code = A600_Execute_Command(huart_module, huart_debug, cmd, delete_timeout, response_buffer, sizeof(response_buffer));

    // --- Step 2: Process the Response ---
    if (response_code == 0x00)
    {
        // SUCCESS!
        sprintf(msg, "User ID %d deleted successfully.\r\n", user_id);
        HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);

        return HAL_OK;
    }
    else
    {
        // FAILURE. (e.g., 0x0B = ID out of range, though we check for that)
        sprintf(msg, "Delete failed. Error Code: 0x%02X\r\n", response_code);
        HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);

        return HAL_ERROR;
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

  /* Configure the System Power */
  SystemPower_Config();

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ICACHE_Init();
  MX_USART2_UART_Init();
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */

  // --- Example: How to use Verify_Finger ---
  // This example will ask to verify ID #5, wait for a finger,
  // and then report if it was a match or not.

  HAL_UART_Transmit(&huart2, (uint8_t*)"--- Verify Example ---\r\n", 24, 100);

  // We want to check if the user is ID #5
  uint8_t id_to_check = 5;

  if (Verify_Finger(&huart3, &huart2, id_to_check) == HAL_OK)
  {
      // It was a match!
      // Turn on a green LED, unlock a door, etc.
      HAL_UART_Transmit(&huart2, (uint8_t*)"Access Granted.\r\n", 17, 100);
      HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_7);
  }
  else
  {
      // It was not a match, or it timed out
      // Turn on a red LED, show "Access Denied"
      HAL_UART_Transmit(&huart2, (uint8_t*)"Access Denied.\r\n", 16, 100);
      HAL_GPIO_TogglePin(GPIOG, GPIO_PIN_2);
  }

  HAL_UART_Transmit(&huart2, (uint8_t*)"----------------------\r\n", 24, 100);


/*

********* Delete Procedure ***************
  // --- Example: How to use Delete_Finger ---
  HAL_UART_Transmit(&huart2, (uint8_t*)"--- Delete Example ---\r\n", 24, 100);

  // We want to delete the user at ID #5
  uint8_t id_to_delete = 5;

  if (Delete_Finger(&huart3, &huart2, id_to_delete) == HAL_OK)
  {
      HAL_UART_Transmit(&huart2, (uint8_t*)"ID 5 has been deleted.\r\n", 24, 100);
  }
  else
  {
      HAL_UART_Transmit(&huart2, (uint8_t*)"Failed to delete ID 5.\r\n", 24, 100);
  }

  HAL_UART_Transmit(&huart2, (uint8_t*)"----------------------\r\n", 24, 100);
*/

  /* USER CODE END 2 */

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
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE4) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = RCC_MSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_4;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_PCLK3;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_MSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief Power Configuration
  * @retval None
  */
static void SystemPower_Config(void)
{
  HAL_PWREx_EnableVddIO2();

  /*
   * Disable the internal Pull-Up in Dead Battery pins of UCPD peripheral
   */
  HAL_PWREx_DisableUCPDDeadBattery();

  /*
   * Switch to SMPS regulator instead of LDO
   */
  if (HAL_PWREx_ConfigSupply(PWR_SMPS_SUPPLY) != HAL_OK)
  {
    Error_Handler();
  }
/* USER CODE BEGIN PWR */
/* USER CODE END PWR */
}

/**
  * @brief ICACHE Initialization Function
  * @param None
  * @retval None
  */
static void MX_ICACHE_Init(void)
{

  /* USER CODE BEGIN ICACHE_Init 0 */

  /* USER CODE END ICACHE_Init 0 */

  /* USER CODE BEGIN ICACHE_Init 1 */

  /* USER CODE END ICACHE_Init 1 */

  /** Enable instruction cache in 1-way (direct mapped cache)
  */
  if (HAL_ICACHE_ConfigAssociativityMode(ICACHE_1WAY) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_ICACHE_Enable() != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ICACHE_Init 2 */

  /* USER CODE END ICACHE_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart2, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart2, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief USART3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART3_UART_Init(void)
{

  /* USER CODE BEGIN USART3_Init 0 */

  /* USER CODE END USART3_Init 0 */

  /* USER CODE BEGIN USART3_Init 1 */

  /* USER CODE END USART3_Init 1 */
  huart3.Instance = USART3;
  huart3.Init.BaudRate = 115200;
  huart3.Init.WordLength = UART_WORDLENGTH_8B;
  huart3.Init.StopBits = UART_STOPBITS_1;
  huart3.Init.Parity = UART_PARITY_NONE;
  huart3.Init.Mode = UART_MODE_TX_RX;
  huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart3.Init.OverSampling = UART_OVERSAMPLING_16;
  huart3.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart3.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart3.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart3) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart3, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart3, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart3) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART3_Init 2 */

  /* USER CODE END USART3_Init 2 */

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
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOG, GPIO_PIN_2, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_7, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);

  /*Configure GPIO pin : USER_BUTTON_Pin */
  GPIO_InitStruct.Pin = USER_BUTTON_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(USER_BUTTON_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PG2 */
  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

  /*Configure GPIO pin : PC7 */
  GPIO_InitStruct.Pin = GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : PA9 PA10 */
  GPIO_InitStruct.Pin = GPIO_PIN_9|GPIO_PIN_10;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PB7 */
  GPIO_InitStruct.Pin = GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM17 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM17)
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
