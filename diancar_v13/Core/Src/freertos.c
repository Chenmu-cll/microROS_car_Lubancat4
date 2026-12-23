/**
  ******************************************************************************
  * @file    freertos.c
  * @brief   FreeRTOS tasks: micro-ROS node, motor/gyro control and OLED.
  ******************************************************************************
  */

#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

#include "microros_app.h"
#include "bsp.h"

/* micro-ROS node task */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "microRos",
  .stack_size = 12000,
  .priority = (osPriority_t)osPriorityNormal,
};

/* 20 ms motor control / 1 ms key scan task */
osThreadId_t controlTaskHandle;
const osThreadAttr_t controlTask_attributes = {
  .name = "control",
  .stack_size = 3072,
  .priority = (osPriority_t)osPriorityAboveNormal,
};

/* OLED display task */
osThreadId_t oledTaskHandle;
const osThreadAttr_t oledTask_attributes = {
  .name = "oled",
  .stack_size = 2048,
  .priority = (osPriority_t)osPriorityBelowNormal,
};

void StartDefaultTask(void *argument);
void StartControlTask(void *argument);
void StartOledTask(void *argument);

void MX_FREERTOS_Init(void)
{
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);
  controlTaskHandle = osThreadNew(StartControlTask, NULL, &controlTask_attributes);
  oledTaskHandle = osThreadNew(StartOledTask, NULL, &oledTask_attributes);
}

void StartDefaultTask(void *argument)
{
  (void)argument;
  microros_app_entry();
}

void StartControlTask(void *argument)
{
  (void)argument;
  uint32_t enc_tick = 0;

  for (;;)
  {
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, GPIO_PIN_RESET);

    Motor_key_scan();
    PG7_key_scan();
    PG8_key_scan();
    PG11_key_scan();

    uint32_t now = uwTick;
    if (now - enc_tick >= 20U)
    {
      enc_tick = now;
      encoder_left  = (int16_t)__HAL_TIM_GET_COUNTER(&htim2);
      encoder_right = (int16_t)__HAL_TIM_GET_COUNTER(&htim3);
      __HAL_TIM_SET_COUNTER(&htim2, 0);
      __HAL_TIM_SET_COUNTER(&htim3, 0);
    }

    jy_turn_update();
    delay_control();

    osDelay(1);
  }
}

void StartOledTask(void *argument)
{
  (void)argument;
  uint32_t oled_tick = 0;

  for (;;)
  {
    uint32_t now = uwTick;
    if (now - oled_tick >= 100U)
    {
      oled_tick = now;

      if (race_timing)
      {
        OLED_ShowString(1, 1, "T:");
        OLED_ShowNum(1, 3, (uwTick - race_start_tick) / 1000, 4);
        OLED_ShowString(1, 7, "s");
      }
      else if (race_elapsed_ms > 0)
      {
        OLED_ShowString(1, 1, "T:");
        OLED_ShowNum(1, 3, race_elapsed_ms / 1000, 4);
        OLED_ShowString(1, 7, "s");
      }

      OLED_ShowString(3, 1, "Yaw:");
      OLED_ShowSignedNum(3, 6, (int16_t)fAngle[2], 5);

      OLED_ShowString(4, 1, motor_enabled ? "ON " : "OFF");
      OLED_ShowString(4, 5, accel_mode ? "AC" : "NO");

      if (accel_mode && motor_enabled)
      {
        OLED_ShowString(2, 1,
            accel_state == ACCEL_ACCELERATING ? "ACC+" :
            accel_state == ACCEL_CRUISING      ? "CRU=" :
            accel_state == ACCEL_DECELERATING  ? "DEC-" :
            accel_state == ACCEL_HOLD          ? "HOLD" : "IDLE");
      }
      else if (accel_mode)
      {
        OLED_ShowString(2, 1, "Dc:");
        OLED_ShowNum(2, 4, cruise_start_ms / 1000, 2);
        OLED_ShowString(2, 6, "s");
      }
    }
    osDelay(20);
  }
}
