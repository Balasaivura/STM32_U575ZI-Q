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

__IO uint32_t BspButtonState = BUTTON_RELEASED;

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
 * @brief  Guides a user through the 3-step fingerprint enrollment process.
 * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
 * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
 * @param  user_id:      The ID (0-63) to store the new fingerprint.
 * @return HAL_OK on success, HAL_ERROR on failure.
 */
HAL_StatusTypeDef Enroll_New_Finger(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t user_id)
{
    char cmd[50];       // To build the command string
    char msg[100];      // To build the debug message
    uint8_t response_buffer[512]; // Buffer to hold response
    uint8_t response_code;
    uint32_t enroll_timeout = 5500; // 5.5s, must be > P1 (5s)

    // Check for valid ID
    if (user_id > 63)
    {
        HAL_UART_Transmit(huart_debug, (uint8_t*)"Error: ID must be 0-63.\r\n", 26, 100);
        return HAL_ERROR;
    }

    // --- PRESS 1 ---
    sprintf(msg, "Enrolling at ID %d. Place finger...\r\n", user_id);
    HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);

    // P1=25 (5s timeout), P2=1 (press 1), P3=user_id
    sprintf(cmd, "AT+ENROLL+25+1+%d\r\n", user_id);

    response_code = A600_Execute_Command(huart_module, huart_debug, cmd, enroll_timeout, response_buffer, sizeof(response_buffer));

    if (response_code != 0x00)
    {
        sprintf(msg, "Error on press 1. Code: 0x%02X\r\n", response_code);
        HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);
        return HAL_ERROR;
    }

    HAL_UART_Transmit(huart_debug, (uint8_t*)"Success. Lift finger...\r\n", 25, 100);
    HAL_Delay(1000); // Wait 1s to force user to lift finger

    // --- PRESS 2 ---
    HAL_UART_Transmit(huart_debug, (uint8_t*)"Place same finger again...\r\n", 28, 100);

    // P1=25, P2=2 (press 2), P3=user_id
    sprintf(cmd, "AT+ENROLL+25+2+%d\r\n", user_id);
    response_code = A600_Execute_Command(huart_module, huart_debug, cmd, enroll_timeout, response_buffer, sizeof(response_buffer));

    if (response_code != 0x00)
    {
        sprintf(msg, "Error on press 2. Code: 0x%02X\r\n", response_code);
        HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);
        return HAL_ERROR;
    }

    HAL_UART_Transmit(huart_debug, (uint8_t*)"Success. Lift finger...\r\n", 25, 100);
    HAL_Delay(1000); // Wait 1s

    // --- PRESS 3 (FINAL) ---
    HAL_UART_Transmit(huart_debug, (uint8_t*)"Place finger one last time...\r\n", 31, 100);

    // P1=25, P2=3 (press 3), P3=user_id
    sprintf(cmd, "AT+ENROLL+25+3+%d\r\n", user_id);
    response_code = A600_Execute_Command(huart_module, huart_debug, cmd, enroll_timeout, response_buffer, sizeof(response_buffer));

    if (response_code != 0x00)
    {
        sprintf(msg, "Error on press 3. Code: 0x%02X\r\n", response_code);
        HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);
        return HAL_ERROR;
    }

    // --- ALL DONE ---
    sprintf(msg, "Enrollment for ID %d SUCCESS!\r\n", user_id);
    HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);

    return HAL_OK;
}

/**
  * @brief  Gets the number of valid fingerprint templates stored in the module.
  * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
  * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
  * @return The number of enrolled users (0-63), or -1 on error.
  */
 int16_t Get_Enrolled_Count(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug)
 {
     char cmd[] = "AT+GET+VALID_TEMP_COUNT\r\n";
     char msg[100];
     uint8_t response_buffer[10]; // Expecting 0x00 [Count_H] [Count_L]
     uint8_t response_code;
     uint32_t cmd_timeout = 500; // This command is fast

     // --- Step 1: Send the Get Count Command ---
     response_code = A600_Execute_Command(huart_module, huart_debug, cmd, cmd_timeout, response_buffer, sizeof(response_buffer));

     // --- Step 2: Process the Response ---
     if (response_code == 0x00) // 0x00 = success [cite: 321]
     {
         // Success. The count is a 2-byte value (High byte first)
         // [cite: 319, 326]
         int16_t count = (response_buffer[1] << 8) | response_buffer[2];

         sprintf(msg, "Module reports %d users enrolled.\r\n", count);
         HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);

         return count;
     }
     else
     {
         // FAILURE.
         sprintf(msg, "Failed to get count. Error Code: 0x%02X\r\n", response_code);
         HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);

         return -1; // Return -1 to indicate an error
     }
 }

 /**
  * @brief  Gets the 8-byte bitmap of all enrolled users (0-63).
  * @param  huart_module: UART handle for the A600 module (e.g., &huart3)
  * @param  huart_debug:  UART handle for the debug PC (e.g., &huart2)
  * @param  out_list_buffer: A pointer to an 8-byte array to store the result.
  * @return HAL_OK on success, HAL_ERROR on failure.
  */
 HAL_StatusTypeDef Get_Enrolled_List(UART_HandleTypeDef *huart_module, UART_HandleTypeDef *huart_debug, uint8_t* out_list_buffer)
 {
     char cmd[] = "AT+GET+ENROLLED_LIST\r\n";
     char msg[100];
     uint8_t response_buffer[20]; // Need at least 1 (code) + 8 (data) = 9 bytes
     uint8_t response_code;
     uint32_t cmd_timeout = 500; // This is a fast command

     // --- Step 1: Send the Command ---
     response_code = A600_Execute_Command(huart_module, huart_debug, cmd, cmd_timeout, response_buffer, sizeof(response_buffer));

     // --- Step 2: Process the Response ---
     if (response_code == 0x00) // 0x00 = success
     {
         // Success. The data starts at response_buffer[1] and is 8 bytes long
         // [cite: 371]
         memcpy(out_list_buffer, &response_buffer[1], 8);

         HAL_UART_Transmit(huart_debug, (uint8_t*)"Got enrolled list.\r\n", 22, 100);
         return HAL_OK;
     }
     else
     {
         // FAILURE.
         sprintf(msg, "Get List failed. Error Code: 0x%02X\r\n", response_code);
         HAL_UART_Transmit(huart_debug, (uint8_t*)msg, strlen(msg), 100);
         return HAL_ERROR;
     }
 }


 /**
  * @brief  Checks the 8-byte list to see if a specific ID is used.
  * @param  id: The ID to check (0-63)
  * @param  list_buffer: The 8-byte buffer from Get_Enrolled_List
  * @return 1 if used, 0 if free.
  */
 uint8_t is_id_used(uint8_t id, uint8_t* list_buffer)
 {
     if (id > 63) return 1; // Invalid ID, treat as "used"

     // Find which byte holds our ID (0-7)
     uint8_t byte_index = id / 8; // e.g., ID 10 is in byte 1 (IDs 8-15)

     // Find which bit in that byte holds our ID (0-7)
     uint8_t bit_index = id % 8;  // e.g., ID 10 is bit 2 of that byte

     // Check if that specific bit is set to 1
     if ((list_buffer[byte_index] & (1 << bit_index)) != 0)
     {
         return 1; // Bit is 1, ID is used
     }

     return 0; // Bit is 0, ID is free
 }

 /**
  * @brief  Scans the enrolled list to find the first available ID (0-63).
  * @param  list_buffer: The 8-byte buffer from Get_Enrolled_List
  * @return The first free ID (0-63), or -1 if the database is full.
  */
 int16_t find_first_free_id(uint8_t* list_buffer)
 {
     for (int16_t id = 0; id <= 63; id++)
     {
         if (is_id_used(id, list_buffer) == 0)
         {
             // This ID is free!
             return id;
         }
     }

     // No free IDs were found
     return -1;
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

  // --- Example: How to find a free ID and enroll ---
  //HAL_UART_Transmit(&huart2, (uint8_t*)"--- Auto-Enroll Example ---\r\n", 30, 100);

  uint8_t enrolled_list[8]; // Array to hold the 8-byte list
  char msg[100];

  // 1. Get the latest list of enrolled users
  if (Get_Enrolled_List(&huart3, &huart2, enrolled_list) == HAL_OK)
  {
      // 2. Find the first free ID
      int16_t free_id = find_first_free_id(enrolled_list);

      if (free_id != -1)
      {
          // 3. We found a free slot!
          sprintf(msg, "Found free ID: %d. Starting enrollment...\r\n", free_id);
          HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), 100);

          // 4. Call the enroll function with this free ID
          Enroll_New_Finger(&huart3, &huart2, (uint8_t)free_id);
      }
      else
      {
          // Database is full
          HAL_UART_Transmit(&huart2, (uint8_t*)"Database is full! Cannot enroll.\r\n", 33, 100);
      }
  }
  else
  {
      // Failed to get the list from the module
      HAL_UART_Transmit(&huart2, (uint8_t*)"Could not get enrolled list.\r\n", 30, 100);
  }

  /* USER CODE END 2 */

  /* USER CODE BEGIN BSP */

  /* USER CODE END BSP */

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
  HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LED_BLUE_GPIO_Port, LED_BLUE_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : USER_BUTTON_Pin */
  GPIO_InitStruct.Pin = USER_BUTTON_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(USER_BUTTON_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LED_RED_Pin */
  GPIO_InitStruct.Pin = LED_RED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED_RED_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LED_GREEN_Pin */
  GPIO_InitStruct.Pin = LED_GREEN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED_GREEN_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : PA9 PA10 */
  GPIO_InitStruct.Pin = GPIO_PIN_9|GPIO_PIN_10;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : LED_BLUE_Pin */
  GPIO_InitStruct.Pin = LED_BLUE_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED_BLUE_GPIO_Port, &GPIO_InitStruct);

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
