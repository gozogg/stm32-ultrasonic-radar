/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : app_freertos.c
  * Description        : FreeRTOS applicative file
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
#include "app_freertos.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ultrasonic.h"
#include "filter.h"
#include <stdio.h>
extern TIM_HandleTypeDef htim2, htim3;
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
#define NUM_SENSORS   2
#define SETTLE_MS     100

typedef struct {
    uint8_t  sensor_id;
    uint8_t  status;          /* ultrasonic_status_t */
    uint16_t raw_mm;
    uint32_t tick;
} raw_msg_t;

typedef struct {
    uint8_t  sensor_id;
    uint8_t  status;          /* ultrasonic_status_t */
    uint8_t  filter_result;   /* filter_result_t */
    uint16_t raw_mm;
    uint16_t filtered_mm;
    uint32_t tick;
} out_msg_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
static ultrasonic_t us1;
static ultrasonic_t us2;


/* USER CODE END Variables */
/* Definitions for sensor */
osThreadId_t sensorHandle;
const osThreadAttr_t sensor_attributes = {
  .name = "sensor",
  .priority = (osPriority_t) osPriorityAboveNormal,
  .stack_size = 128 * 4
};
/* Definitions for filter */
osThreadId_t filterHandle;
const osThreadAttr_t filter_attributes = {
  .name = "filter",
  .priority = (osPriority_t) osPriorityNormal,
  .stack_size = 128 * 4
};
/* Definitions for print */
osThreadId_t printHandle;
const osThreadAttr_t print_attributes = {
  .name = "print",
  .priority = (osPriority_t) osPriorityLow,
  .stack_size = 1024 * 4
};
/* Definitions for raw_q */
osMessageQueueId_t raw_qHandle;
const osMessageQueueAttr_t raw_q_attributes = {
  .name = "raw_q"
};
/* Definitions for out_q */
osMessageQueueId_t out_qHandle;
const osMessageQueueAttr_t out_q_attributes = {
  .name = "out_q"
};
/* Definitions for echo_fin_1 */
osSemaphoreId_t echo_fin_1Handle;
const osSemaphoreAttr_t echo_fin_1_attributes = {
  .name = "echo_fin_1"
};
/* Definitions for echo_fin_2 */
osSemaphoreId_t echo_fin_2Handle;
const osSemaphoreAttr_t echo_fin_2_attributes = {
  .name = "echo_fin_2"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */
  /* creation of echo_fin_1 */
  echo_fin_1Handle = osSemaphoreNew(1, 0, &echo_fin_1_attributes);

  /* creation of echo_fin_2 */
  echo_fin_2Handle = osSemaphoreNew(1, 0, &echo_fin_2_attributes);

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */
  /* creation of raw_q */
  raw_qHandle = osMessageQueueNew (16, sizeof(raw_msg_t), &raw_q_attributes);
  /* creation of out_q */
  out_qHandle = osMessageQueueNew (16, sizeof(out_msg_t), &out_q_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */
  /* creation of sensor */
  sensorHandle = osThreadNew(StartSensorTask, NULL, &sensor_attributes);

  /* creation of filter */
  filterHandle = osThreadNew(StartFilterTask, NULL, &filter_attributes);

  /* creation of print */
  printHandle = osThreadNew(StartPrintTask, NULL, &print_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}
/* USER CODE BEGIN Header_StartSensorTask */
/**
* @brief Function implementing the sensor thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartSensorTask */
void StartSensorTask(void *argument)
{
  /* USER CODE BEGIN sensor */
  ultrasonic_t *sensors[NUM_SENSORS] = { &us1, &us2 };

  ultrasonic_init(&us1, &htim3, TIM_CHANNEL_2,
                  SENSOR1_TRIG_GPIO_Port, SENSOR1_TRIG_Pin, GPIO_PIN_SET, echo_fin_1Handle);
  ultrasonic_init(&us2, &htim2, TIM_CHANNEL_2,
                  SENSOR2_TRIG_GPIO_Port, SENSOR2_TRIG_Pin, GPIO_PIN_SET, echo_fin_2Handle);

  for(;;)
  {
    for (uint8_t i = 0; i < NUM_SENSORS; i++)
    {
      uint16_t width_us = 0;
      raw_msg_t m = {0};
      m.sensor_id = i;
      m.tick      = osKernelGetTickCount();
      m.status    = (uint8_t)ultrasonic_measure(sensors[i], &width_us);
      if (m.status == ULTRASONIC_OK) {
        m.raw_mm = (uint16_t)ultrasonic_us_to_mm(width_us, ULTRASONIC_DEFAULT_TEMP_X10);
      }
      osMessageQueuePut(raw_qHandle, &m, 0, 0);   /* never block sensing */
      osDelay(SETTLE_MS);                          /* quiet time between pings */
    }
  }
  /* USER CODE END sensor */
}

/* USER CODE BEGIN Header_StartFilterTask */
/**
* @brief Function implementing the filter thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartFilterTask */
void StartFilterTask(void *argument)
{
  /* USER CODE BEGIN filter */
	dist_filter_t filters[NUM_SENSORS];
	for (int i = 0; i < NUM_SENSORS; i++) {
	    filter_init(&filters[i], 50, 3);
	}

	  for(;;)
	  {
	    for (uint8_t i = 0; i < NUM_SENSORS; i++)
	    {
			raw_msg_t in;
			if (osMessageQueueGet(raw_qHandle, &in, NULL, osWaitForever) != osOK) {
			  continue;
			}
	      out_msg_t m = {0};
	      m.sensor_id = in.sensor_id;
	      m.status = in.status;
	      m.tick = in.tick;
	      m.raw_mm = in.raw_mm;

	      if (in.status == ULTRASONIC_OK) {
	    	  uint16_t filt = 0;
			  m.filter_result = (uint8_t)filter_update(&filters[i], in.raw_mm, &filt);
			  m.filtered_mm = filt;
	      }
	      osMessageQueuePut(out_qHandle, &m, 0, 0);
	    }
	  }

  /* USER CODE END filter */
}

/* USER CODE BEGIN Header_StartPrintTask */
/**
* @brief Function implementing the print thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartPrintTask */
void StartPrintTask(void *argument)
{
  /* USER CODE BEGIN print */
  for(;;)
  {
    out_msg_t m;
    if (osMessageQueueGet(out_qHandle, &m, NULL, osWaitForever) != osOK) {
      continue;
    }

    if (m.status == ULTRASONIC_OK) {
      printf("%u,%u,%u,%u\r\n", (unsigned)(m.sensor_id + 1), m.raw_mm,
             m.filtered_mm, m.filter_result);
    } else {
      printf("S%u: %s\r\n", (unsigned)(m.sensor_id + 1),
             ultrasonic_status_str((ultrasonic_status_t)m.status));
    }
  }
  /* USER CODE END print */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
	ultrasonic_on_capture(&us1, htim);
	ultrasonic_on_capture(&us2, htim);
}
/* USER CODE END Application */

