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
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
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

COM_InitTypeDef BspCOMInit;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void SystemPower_Config(void);
static void MX_GPIO_Init(void);
static void MX_ICACHE_Init(void);
static void MX_USART2_UART_Init(void);

void stepper_set_pins(uint8_t s0, uint8_t s1, uint8_t s2, uint8_t s3);
void stepper_step_once(int dir, uint32_t *current_step);
void rotate_steps_blocking(int dir, uint32_t steps);
void send_uart_msg_from_main(const char *s);
void process_uart_command(char *cmd);

/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

uint8_t rx_byte;        // 1 byte buffer for receiving
char rx_buffer[64];     // Buffer for full command
volatile uint8_t rx_idx = 0;

/* Command queue (single-slot) - ISR -> main loop handoff */
char cmd_queue[64];
volatile uint8_t cmd_pending = 0;

/* UART transmit request from ISRs (EXTI feedback) */
char uart_msg_buf[128];
volatile uint8_t uart_msg_pending = 0;

/* Motor / LED pins mapping (as requested) */
#define STEPPER_PIN_0 GPIO_PIN_0  // PC0
#define STEPPER_PIN_1 GPIO_PIN_1  // PC1
#define STEPPER_PIN_2 GPIO_PIN_2  // PC2
#define STEPPER_PIN_3 GPIO_PIN_3  // PC3
#define STEPPER_PORT GPIOC

#define LED_BUTTON_PIN GPIO_PIN_7 // PC7
#define LED_BUTTON_PORT GPIOC

#define LED_UART_PIN GPIO_PIN_7   // PB7
#define LED_UART_PORT GPIOB

#define USER_BUTTON_PORT GPIOC
#define USER_BUTTON_PIN  GPIO_PIN_13

/* Stepper config */
#define STEPS_PER_REV 2048   // typical 28BYJ-48 (may change for your motor)
volatile int motor_running = 0;         // 0 = stopped, 1 = running
volatile int motor_direction = 1;       // 1 = CW, -1 = CCW
uint32_t step_delay_ms = 3;             // delay between steps for continuous rotation

/* 4-step wave drive sequence (single-coil wave drive) */
static const uint8_t step_sequence[4][4] = {
    {1, 0, 0, 1}, // Step 0
    {1, 1, 0, 0}, // Step 1
    {0, 1, 1, 0}, // Step 2
    {0, 0, 1, 1}  // Step 3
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
  /* USER CODE BEGIN 2 */
  /* Start UART receive interrupt for single byte */
    HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
  /* USER CODE END 2 */

  /* Initialize leds */
  BSP_LED_Init(LED_GREEN);
  BSP_LED_Init(LED_BLUE);
  BSP_LED_Init(LED_RED);

  /* Initialize USER push-button, will be used to trigger an interrupt each time it's pressed.*/
  BSP_PB_Init(BUTTON_USER, BUTTON_MODE_EXTI);

  /* Initialize COM1 port (115200, 8 bits (7-bit data + 1 stop bit), no parity */
  BspCOMInit.BaudRate   = 115200;
  BspCOMInit.WordLength = COM_WORDLENGTH_8B;
  BspCOMInit.StopBits   = COM_STOPBITS_1;
  BspCOMInit.Parity     = COM_PARITY_NONE;
  BspCOMInit.HwFlowCtl  = COM_HWCONTROL_NONE;
  if (BSP_COM_Init(COM1, &BspCOMInit) != BSP_ERROR_NONE)
  {
    Error_Handler();
  }

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  uint32_t continuous_seq_pos = 0;
  char local_cmd[64];
  while (1)
  {
	  /* 1) If a complete command was queued by ISR, process it here (not in ISR) */
	      if (cmd_pending)
	      {
	        /* atomically copy command and clear pending flag */
	        __disable_irq();
	        strncpy(local_cmd, cmd_queue, sizeof(local_cmd)-1);
	        local_cmd[sizeof(local_cmd)-1] = '\0';
	        cmd_pending = 0;
	        __enable_irq();

	        /* Process the command (blocking allowed here) */
	        /* Trim leading/trailing whitespace */
	        char *s = local_cmd;
	        while (isspace((unsigned char)*s)) s++;
	        /* Convert to uppercase for easier compare */
	        for (char *p = s; *p; ++p) *p = (char)toupper((unsigned char)*p);

	        /* Process tokens */
	        char token1[16] = {0}, token2[32] = {0};
	        int toks = sscanf(s, "%15s %31s", token1, token2);

	        if (toks >= 1)
	        {
	          if (strcmp(token1, "LED2") == 0 && toks == 2)
	          {
	            if (strcmp(token2, "ON") == 0)
	            {
	              HAL_GPIO_WritePin(LED_UART_PORT, LED_UART_PIN, GPIO_PIN_SET);
	              send_uart_msg_from_main("LED2 ON\r\n");
	            }
	            else if (strcmp(token2, "OFF") == 0)
	            {
	              HAL_GPIO_WritePin(LED_UART_PORT, LED_UART_PIN, GPIO_PIN_RESET);
	              send_uart_msg_from_main("LED2 OFF\r\n");
	            }
	            else
	            {
	              send_uart_msg_from_main("LED2 Unknown Arg\r\n");
	            }
	          }
	          else if (strcmp(token1, "LED1") == 0 && toks == 2)
	          {
	            /* Remote control for LED1 if needed */
	            if (strcmp(token2, "ON") == 0) {
	              HAL_GPIO_WritePin(LED_BUTTON_PORT, LED_BUTTON_PIN, GPIO_PIN_SET);
	              send_uart_msg_from_main("LED1 ON\r\n");
	            } else if (strcmp(token2, "OFF") == 0) {
	              HAL_GPIO_WritePin(LED_BUTTON_PORT, LED_BUTTON_PIN, GPIO_PIN_RESET);
	              send_uart_msg_from_main("LED1 OFF\r\n");
	            } else send_uart_msg_from_main("LED1 Unknown Arg\r\n");
	          }
	          else if (strcmp(token1, "MOTOR") == 0)
	          {
	            if (toks == 1)
	            {
	              send_uart_msg_from_main("MOTOR requires argument (ON/OFF/CW/CCW/<angle>)\r\n");
	            }
	            else
	            {
	              if (strcmp(token2, "ON") == 0)
	              {
	                motor_running = 1; // continuous run in main loop
	                send_uart_msg_from_main("Motor: Continuous ON\r\n");
	              }
	              else if (strcmp(token2, "OFF") == 0)
	              {
	                motor_running = 0;
	                /* release coils */
	                stepper_set_pins(0,0,0,0);
	                send_uart_msg_from_main("Motor: OFF\r\n");
	              }
	              else if (strcmp(token2, "CW") == 0)
	              {
	                /* Immediately start CW continuous rotation */
	                motor_direction = 1;
	                motor_running = 1;
	                send_uart_msg_from_main("Motor: Start CW continuous\r\n");
	              }
	              else if (strcmp(token2, "CCW") == 0)
	              {
	                motor_direction = -1;
	                motor_running = 1;
	                send_uart_msg_from_main("Motor: Start CCW continuous\r\n");
	              }
	              else
	              {
	                /* interpret as angle: can be signed */
	                int angle = atoi(token2); // angle in degrees; negative = CCW
	                if (angle == 0 && token2[0] != '0') {
	                  send_uart_msg_from_main("Motor: Invalid angle\r\n");
	                } else {
	                  int dir = (angle >= 0) ? 1 : -1;
	                  if (angle < 0) angle = -angle;
	                  /* compute steps: STEPS_PER_REV * (angle/360) */
	                  uint32_t steps = (uint32_t)(((uint64_t)STEPS_PER_REV * (uint32_t)angle) / 360U);
	                  if (steps == 0) steps = 1;
	                  /* Ensure continuous run is off while performing angle move */
	                  uint8_t prev_running = motor_running;
	                  motor_running = 0;
	                  char tmp[80];
	                  snprintf(tmp, sizeof(tmp), "Motor: Rotating %d deg -> %lu steps\r\n", dir * angle, (unsigned long)steps);
	                  send_uart_msg_from_main(tmp);

	                  /* perform blocking rotation here (main context) */
	                  rotate_steps_blocking(dir, steps);

	                  /* restore previous continuous state */
	                  motor_running = prev_running;
	                  send_uart_msg_from_main("Motor: Angle rotation done\r\n");
	                }
	              }
	            }
	          }
	          else
	          {
	            send_uart_msg_from_main("Unknown Command\r\n");
	          }
	        }
	      }

	      /* 2) If EXTI requested a UART message, send it from main context */
	      if (uart_msg_pending)
	      {
	        __disable_irq();
	        char tmp_msg[128];
	        strncpy(tmp_msg, uart_msg_buf, sizeof(tmp_msg)-1);
	        tmp_msg[sizeof(tmp_msg)-1] = '\0';
	        uart_msg_pending = 0;
	        __enable_irq();

	        HAL_UART_Transmit(&huart2, (uint8_t *)tmp_msg, strlen(tmp_msg), HAL_MAX_DELAY);
	      }

	      /* 3) Continuous motor rotation handling (non-blocking) */
	      if (motor_running)
	      {
	        /* advance one step */
	        stepper_step_once(motor_direction, &continuous_seq_pos);
	        HAL_Delay(step_delay_ms);
	      }
	      else
	      {
	        /* small idle delay */
	        HAL_Delay(10);
	      }	      /* USER CODE END WHILE */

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

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3
                          , GPIO_PIN_RESET);


  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : PC0 PC1 PC2 PC3*/
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /* Configure PB7 (LED2) as output */
    GPIO_InitStruct.Pin = LED_UART_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_UART_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(LED_UART_PORT, LED_UART_PIN, GPIO_PIN_RESET);

    /* Configure PC7 (LED1) as output */
      GPIO_InitStruct.Pin = LED_BUTTON_PIN;
      GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
      GPIO_InitStruct.Pull = GPIO_NOPULL;
      GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
      HAL_GPIO_Init(LED_BUTTON_PORT, &GPIO_InitStruct);
      HAL_GPIO_WritePin(LED_BUTTON_PORT, LED_BUTTON_PIN, GPIO_PIN_RESET);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/* Set the 4 pins PC0..PC3 according to values 0/1 */
void stepper_set_pins(uint8_t s0, uint8_t s1, uint8_t s2, uint8_t s3)
{
  HAL_GPIO_WritePin(STEPPER_PORT, STEPPER_PIN_0, s0 ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(STEPPER_PORT, STEPPER_PIN_1, s1 ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(STEPPER_PORT, STEPPER_PIN_2, s2 ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(STEPPER_PORT, STEPPER_PIN_3, s3 ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/* Perform a single micro-step in given direction; updates current_step */
void stepper_step_once(int dir, uint32_t *current_step)
{
  /* Using 4-step sequence. Sequence index is modulo 4. */
  uint32_t seq_index = (*current_step) % 4;
  /* apply pattern */
  stepper_set_pins(step_sequence[seq_index][0],
                   step_sequence[seq_index][1],
                   step_sequence[seq_index][2],
                   step_sequence[seq_index][3]);

  /* advance or reverse sequence */
  if (dir >= 0)
  {
    (*current_step) = ((*current_step) + 1) % 4;
  }
  else
  {
    (*current_step) = ((*current_step) + 3) % 4; // -1 mod 4
  }
}

/* Blocking rotation by number of full micro-steps */
void rotate_steps_blocking(int dir, uint32_t steps)
{
  uint32_t cur = 0;
  for (uint32_t i = 0; i < steps; ++i)
  {
    stepper_step_once(dir, &cur);
    HAL_Delay(step_delay_ms);
  }
  /* After requested rotation we stop applying coils to avoid heating:
     set all pins low */
  stepper_set_pins(0,0,0,0);
}

/* --------------------------- UART helpers ----------------------------- */

void send_uart_msg_from_main(const char *s)
{
  HAL_UART_Transmit(&huart2, (uint8_t *)s, strlen(s), HAL_MAX_DELAY);
}
/* ----------------------- Callback: UART RX complete ------------------ */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART2)
  {
    /* If newline, finalize command */
    if (rx_byte == '\r' || rx_byte == '\n')
    {
      if (rx_idx > 0)
      {
        rx_buffer[rx_idx] = '\0';

        /* Copy to cmd_queue if not already pending (simple single-slot queue) */
        if (!cmd_pending)
        {
          /* perform atomic copy */
          __disable_irq();
          strncpy((char *)cmd_queue, rx_buffer, sizeof(cmd_queue)-1);
          cmd_queue[sizeof(cmd_queue)-1] = '\0';
          cmd_pending = 1;
          __enable_irq();
        }
        /* else drop command (main loop still processing previous) */

        rx_idx = 0;
      }
      else
      {
        /* empty line - ignore */
        rx_idx = 0;
      }
    }
    else
    {
      /* store char if space available */
      if (rx_idx < (sizeof(rx_buffer) - 1))
      {
        rx_buffer[rx_idx++] = (char)rx_byte;
      }
      else
      {
        /* overflow - reset buffer to avoid stuck state */
        rx_idx = 0;
      }
    }

    /* always restart receive for next byte */
    HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
  }
}

/* ----------------------- EXTI Button callback ------------------------- */
/* Called by HAL when EXTI line for user button triggers */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == USER_BUTTON_PIN)
  {
    HAL_GPIO_TogglePin(LED_BUTTON_PORT, LED_BUTTON_PIN);

    /* queue a small UART feedback message (do not call HAL_UART_Transmit here) */
    __disable_irq();
    snprintf(uart_msg_buf, sizeof(uart_msg_buf), "Button pressed - LED toggled\r\n");
    uart_msg_pending = 1;
    __enable_irq();
  }
}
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
