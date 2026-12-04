#include "usart.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* HAL 通过句柄保存外设实例、配置和收发状态。两个 DMA 句柄分别管理收发通道。 */
UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_rx;
DMA_HandleTypeDef hdma_usart2_tx;
UART_HandleTypeDef huart3;
DMA_HandleTypeDef hdma_usart3_rx;
DMA_HandleTypeDef hdma_usart3_tx;

/* 串口配置为 115200 波特、8 位数据、无校验、1 位停止位。
 * 收发均使能，无硬件流控；16 倍过采样用于接收位判定。
 * HAL_UART_Init 首次初始化句柄时调用底层配置回调，失败则进入 Error_Handler。
 */

void MX_USART3_UART_Init(void)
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
  if (HAL_UART_Init(&huart3) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART3_Init 2 */

  /* USER CODE END USART3_Init 2 */

}

/* 初始化 HC-05 数据串口，使用默认映射 PA2/PA3。 */
void MX_USART2_UART_Init(void)
{
  huart2.Instance = USART2;
  huart2.Init = (UART_InitTypeDef){
    9600U, UART_WORDLENGTH_8B, UART_STOPBITS_1, UART_PARITY_NONE,
    UART_MODE_TX_RX, UART_HWCONTROL_NONE, UART_OVERSAMPLING_16
  };
  if (HAL_UART_Init(&huart2) != HAL_OK)
    Error_Handler();
}

/* 两个通道都按字节搬运，普通模式由空闲或传输完成事件结束。 */
static void InitBluetoothDMA(DMA_HandleTypeDef *dma, DMA_Channel_TypeDef *channel,
                             uint32_t direction)
{
  dma->Instance = channel;
  dma->Init.Direction = direction;
  dma->Init.PeriphInc = DMA_PINC_DISABLE;
  dma->Init.MemInc = DMA_MINC_ENABLE;
  dma->Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
  dma->Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
  dma->Init.Mode = DMA_NORMAL;
  dma->Init.Priority = DMA_PRIORITY_LOW;
  if (HAL_DMA_Init(dma) != HAL_OK)
    Error_Handler();
}

/* 底层初始化回调，按句柄中的外设实例配置时钟、GPIO、DMA 和中断。 */
void HAL_UART_MspInit(UART_HandleTypeDef* uartHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if (uartHandle->Instance == USART2)
  {
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();

    GPIO_InitStruct.Pin = GPIO_PIN_2;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    InitBluetoothDMA(&hdma_usart2_rx, DMA1_Channel6, DMA_PERIPH_TO_MEMORY);
    InitBluetoothDMA(&hdma_usart2_tx, DMA1_Channel7, DMA_MEMORY_TO_PERIPH);
    __HAL_LINKDMA(uartHandle, hdmarx, hdma_usart2_rx);
    __HAL_LINKDMA(uartHandle, hdmatx, hdma_usart2_tx);

    /* 串口和 DMA 使用相同抢占优先级，接收回调不会互相嵌套。 */
    HAL_NVIC_SetPriority(DMA1_Channel6_IRQn, 0, 0);
    HAL_NVIC_SetPriority(DMA1_Channel7_IRQn, 0, 0);
    HAL_NVIC_SetPriority(USART2_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(DMA1_Channel6_IRQn);
    HAL_NVIC_EnableIRQ(DMA1_Channel7_IRQn);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
  }
  else
  if(uartHandle->Instance==USART3)
  {
  /* USER CODE BEGIN USART3_MspInit 0 */

  /* USER CODE END USART3_MspInit 0 */
    /* 开启 USART3 外设时钟 */
    __HAL_RCC_USART3_CLK_ENABLE();

    __HAL_RCC_GPIOB_CLK_ENABLE();
    /**USART3 引脚与收发信号对应关系
    PB10     ------> USART3_TX
    PB11     ------> USART3_RX
    */
    /* PB10 使用复用推挽输出，由串口驱动；PB11 为无内部上下拉的输入。 */
    GPIO_InitStruct.Pin = GPIO_PIN_10;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_11;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* 主程序先用 MX_DMA_Init 开启 DMA1 时钟和通道中断。
     * 接收使用 DMA1 通道 3，从固定的串口数据寄存器逐字节搬到递增的内存地址。
     * 普通模式下一轮传输结束后需重新启动。此处只配置通道，接收由主程序发起。
     */
    hdma_usart3_rx.Instance = DMA1_Channel3;
    hdma_usart3_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_usart3_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart3_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart3_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart3_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart3_rx.Init.Mode = DMA_NORMAL;
    hdma_usart3_rx.Init.Priority = DMA_PRIORITY_LOW;
    if (HAL_DMA_Init(&hdma_usart3_rx) != HAL_OK)
    {
      Error_Handler();
    }

    /* 把接收 DMA 句柄挂到 UART 句柄，并让 DMA 回调能找到所属 UART。 */
    __HAL_LINKDMA(uartHandle,hdmarx,hdma_usart3_rx);

    /* 发送使用 DMA1 通道 2，方向相反：从递增的内存地址逐字节写入固定寄存器。
     * 关联发送句柄后，仍需上层发起发送才会搬运数据。
     */
    hdma_usart3_tx.Instance = DMA1_Channel2;
    hdma_usart3_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_usart3_tx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart3_tx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart3_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart3_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart3_tx.Init.Mode = DMA_NORMAL;
    hdma_usart3_tx.Init.Priority = DMA_PRIORITY_LOW;
    if (HAL_DMA_Init(&hdma_usart3_tx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmatx,hdma_usart3_tx);

    /* USART3 中断入口用于处理串口空闲等事件。DMA 搬运完成则走各自的通道中断 */
    /* 先设置抢占优先级和子优先级，再在中断控制器中启用 USART3。
     * 主程序用 HAL_UARTEx_ReceiveToIdle_DMA 启动接收，并关闭 DMA 半传输通知。
     * 串口空闲或接收缓冲区填满时，HAL 可调用主程序的接收事件回调。
     */
    HAL_NVIC_SetPriority(USART3_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(USART3_IRQn);
  /* USER CODE BEGIN USART3_MspInit 1 */

  /* USER CODE END USART3_MspInit 1 */
  }
}

/* 反初始化时释放本串口占用的硬件资源。 */
void HAL_UART_MspDeInit(UART_HandleTypeDef* uartHandle)
{

  if (uartHandle->Instance == USART2)
  {
    HAL_NVIC_DisableIRQ(USART2_IRQn);
    HAL_NVIC_DisableIRQ(DMA1_Channel6_IRQn);
    HAL_NVIC_DisableIRQ(DMA1_Channel7_IRQn);
    __HAL_RCC_USART2_CLK_DISABLE();
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_2 | GPIO_PIN_3);
    HAL_DMA_DeInit(uartHandle->hdmarx);
    HAL_DMA_DeInit(uartHandle->hdmatx);
  }
  else
  if(uartHandle->Instance==USART3)
  {
  /* USER CODE BEGIN USART3_MspDeInit 0 */

  /* USER CODE END USART3_MspDeInit 0 */
    /* 关闭 USART3 外设时钟 */
    __HAL_RCC_USART3_CLK_DISABLE();

    /**USART3 引脚与收发信号对应关系
    PB10     ------> USART3_TX
    PB11     ------> USART3_RX
    */
    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_10|GPIO_PIN_11);

    /* 释放串口接收和发送对应的 DMA 通道 */
    HAL_DMA_DeInit(uartHandle->hdmarx);
    HAL_DMA_DeInit(uartHandle->hdmatx);

    /* 在中断控制器中禁用 USART3 的中断入口 */
    HAL_NVIC_DisableIRQ(USART3_IRQn);
  /* USER CODE BEGIN USART3_MspDeInit 1 */

  /* USER CODE END USART3_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
