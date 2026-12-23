/**
  ******************************************************************************
  * @file    microros_app.h
  * @brief   micro-ROS application entry points for diancar_v13 (STM32F407ZGT6).
  *
  *          USART1 (PA9 = TX, PA10 = RX) 115200 8N1 is used as the micro-ROS
  *          serial transport. It is initialised by microros_uart_init() because
  *          the CubeMX .ioc of the original car project does not contain USART1.
  ******************************************************************************
  */

#ifndef __MICROROS_APP_H
#define __MICROROS_APP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/** USART1 handle used as the micro-ROS transport (PA9 = TX, PA10 = RX). */
extern UART_HandleTypeDef huart1;

/** Initialise USART1 (115200 8N1, PA9/PA10) without touching CubeMX's UART5. */
void microros_uart_init(void);

/** Enable the USART1 NVIC vector (priority 5, safe for FreeRTOS). */
void microros_uart_irq_enable(void);

/** Called from the shared HAL_UART_RxCpltCallback() for USART1 bytes. */
void microros_uart_rx_complete(UART_HandleTypeDef *huart);

/** micro-ROS application task body (never returns). */
void microros_app_entry(void);

#ifdef __cplusplus
}
#endif

#endif /* __MICROROS_APP_H */
