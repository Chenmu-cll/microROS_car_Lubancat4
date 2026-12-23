/**
  ******************************************************************************
  * @file    microros_uart.c
  * @brief   USART1 (PA9 = TX, PA10 = RX) for the micro-ROS serial transport.
  *
  *          The original diancar_v13 .ioc only configures UART5 for the JY901S,
  *          so USART1 is initialised here instead of in CubeMX-generated code.
  *          HAL_UART_MspInit() in usart.c has no USART1 branch, therefore the
  *          clock and GPIO pins are configured here before HAL_UART_Init().
  ******************************************************************************
  */

#include "main.h"
#include "microros_app.h"

UART_HandleTypeDef huart1;

void microros_uart_init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_USART1_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /**USART1 GPIO Configuration
  PA9  ------> USART1_TX
  PA10 ------> USART1_RX
  */
  GPIO_InitStruct.Pin = GPIO_PIN_9 | GPIO_PIN_10;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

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
}

void microros_uart_irq_enable(void)
{
  HAL_NVIC_SetPriority(USART1_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(USART1_IRQn);
}

void USART1_IRQHandler(void)
{
  HAL_UART_IRQHandler(&huart1);
}
