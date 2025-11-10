/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32u5xx_hal.h"
#include "stm32u5xx_nucleo.h"
#include <stdio.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* If the example macros are not defined in your device headers, define them here */
#ifndef ADDR_FLASH_PAGE_16
  #ifdef FLASH_PAGE_SIZE
    #define ADDR_FLASH_PAGE_16   (FLASH_BASE + ((uint32_t)FLASH_PAGE_SIZE * 16U))
  #else
    /* fallback page size for your device - adjust if your device uses a different page size */
    #define ADDR_FLASH_PAGE_16   (FLASH_BASE + ((uint32_t)0x800U * 16U))   /* 0x800 = 2KB page example */
  #endif
#endif

#ifndef ADDR_FLASH_PAGE_127
  #ifdef FLASH_PAGE_SIZE
    #define ADDR_FLASH_PAGE_127  (FLASH_BASE + ((uint32_t)FLASH_PAGE_SIZE * 127U))
  #else
    #define ADDR_FLASH_PAGE_127  (FLASH_BASE + ((uint32_t)0x800U * 127U))
  #endif
#endif

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
