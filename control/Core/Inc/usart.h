/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * 文件：usart.h
  * 说明：声明 USART3 的共享句柄和初始化接口。
  ******************************************************************************
  * 版权与许可
  *
  * 版权所有 © 2025 意法半导体。保留所有权利。
  *
  * 许可条款见本软件组件根目录的 LICENSE 文件。
  * 若未随附 LICENSE 文件，则本软件按原样提供。
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* 防止头文件重复包含 -------------------------------------*/
#ifndef __USART_H__
#define __USART_H__

#ifdef __cplusplus
extern "C" {
#endif

/* 头文件 ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* usart.c 定义的共享句柄，主程序通过它发起串口接收。 */
extern UART_HandleTypeDef huart2;
extern UART_HandleTypeDef huart3;

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

/* 配置串口及其底层资源。主程序应先初始化 DMA，再调用本函数。 */
void MX_USART2_UART_Init(void);
void MX_USART3_UART_Init(void);

/* USER CODE BEGIN Prototypes */

/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* 结束头文件保护 */

