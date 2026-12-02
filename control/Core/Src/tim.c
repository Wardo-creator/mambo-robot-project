/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    tim.c
  * @brief   配置本工程使用的四个定时器及其时钟、中断和输出引脚。
  ******************************************************************************

/* USER CODE END Header */
/* 头文件 ------------------------------------------------------------------*/
#include "tim.h"

/* USER CODE BEGIN 0 */
/* 本文件配置四个定时器。HAL 通过句柄识别硬件实例并保存初始化参数。
 * 在当前系统时钟配置下，TIM1 使用 72 MHz 的 APB2 时钟。
 * TIM2～TIM4 位于 APB1，APB1 分频为 2，因此定时器输入时钟为 36 MHz 的两倍。
 * PSC 是预分频寄存器，其值加 1 才是实际分频倍数。ARR 是自动重装寄存器，
 * 向上计数时从 0 数到 ARR，再回到 0。更新周期 = (PSC + 1) × (ARR + 1) ÷ 定时器输入频率。
 * 四个 htim 句柄在此定义，main.c 和 Servo.c 通过 tim.h 使用同一份实例与状态。
 */
TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim4;

/* TIM1 初始化：腿部舵机的四路脉宽调制输出 */
void MX_TIM1_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */
  /* TIM1 的四个通道驱动腿部舵机。预分频 72 后每个节拍为 1 微秒，
   * 每 20000 个节拍重复一次，对应 20 ms 周期（50 Hz）。
   */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 72-1;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 20000-1;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  /* HAL_TIM_Base_Init 设置计数基准，首次初始化时调用 MSP 回调开启外设时钟。
   */
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* HAL_TIM_ConfigClockSource 选用内部定时器时钟，无需从外部引脚输入计数脉冲。
   * HAL_TIM_PWM_Init 初始化脉宽调制功能，随后逐通道配置输出。
   * 初始化失败时进入 Error_Handler；成功后仍需由 Servo_Init 启动通道输出。
   */
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  /* HAL_TIMEx_MasterConfigSynchronization 配置触发输出与主从模式，本工程各定时器独立计数。
   */
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  /* 配置函数接收句柄、通道参数和通道号。PWM1 高有效模式下，比较值决定高电平宽度。
   * Pulse 初值为 0，对应捕获/比较寄存器 CCR 的初值。向上计数时，计数值小于 CCR 的区间输出高电平。
   * 例如 CCR 为 1500 时，高电平持续 1500 微秒，整个周期仍为 20 ms。
   * Servo_Init 启动输出，后续 Servo.c 的角度接口写入 CCR 来调整脉宽。
   */
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_3) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_4) != HAL_OK)
  {
    Error_Handler();
  }
  /* TIM1 是高级定时器，可配置刹车输入和死区。这里禁用刹车并把死区设为 0。
   */
  sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_DISABLE;
  sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
  sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
  sBreakDeadTimeConfig.DeadTime = 0;
  sBreakDeadTimeConfig.BreakState = TIM_BREAK_DISABLE;
  sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &sBreakDeadTimeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  HAL_TIM_MspPostInit(&htim1);

}
/* TIM2 初始化：尾舵机的脉宽调制输出 */
void MX_TIM2_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* TIM2 通道 1 驱动尾舵机，使用与 TIM1 相同的 1 微秒计数节拍和 20 ms PWM 周期。
   * 两个定时器各自计数。TIM2 只配置通道 1，由后置初始化将其输出连到 PA15。
   */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 72-1;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 20000-1;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */
  HAL_TIM_MspPostInit(&htim2);

}
/* TIM3 初始化：微秒计时 */
void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM3_Init 1 */
  /* TIM3 用作基本计时器，每个节拍为 1 微秒，计数范围为 0～65535。
   * bsp_dht11.c 在需要延时时清零计数值、启动 TIM3，轮询到目标值后停止。
   * 此处只配置计数基准，延时过程由驱动发起，无需启动 TIM3 中断。
   */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 72-1;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 65535;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */

}
/* TIM4 初始化：屏幕刷新的毫秒节拍 */
void MX_TIM4_Init(void)
{

  /* USER CODE BEGIN TIM4_Init 0 */

  /* USER CODE END TIM4_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM4_Init 1 */
  /* TIM4 的输入时钟经 7200 分频得到 10 kHz，每 10 个节拍产生一次更新事件，即每 1 ms 一次。
   * main.c 用 HAL_TIM_Base_Start_IT 启动计数及更新中断。计数回到 0 时产生更新事件。
   * TIM4_IRQHandler 将事件交给 HAL_TIM_IRQHandler，再由周期回调为 OLED 累加节拍。
   * 实际刷屏由主循环执行，中断只负责计数。
   */

  /* USER CODE END TIM4_Init 1 */
  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 7200-1;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 10-1;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim4) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim4, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

/* MSP 初始化是 HAL 调用的底层硬件配置回调。按句柄中的实例开启相应外设时钟。
 */
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef* tim_baseHandle)
{

  if(tim_baseHandle->Instance==TIM1)
  {
    /* 开启 TIM1 外设时钟，使定时器寄存器可访问 */
    __HAL_RCC_TIM1_CLK_ENABLE();
  }
  else if(tim_baseHandle->Instance==TIM2)
  {
    /* 开启 TIM2 外设时钟，使定时器寄存器可访问 */
    __HAL_RCC_TIM2_CLK_ENABLE();
  }
  else if(tim_baseHandle->Instance==TIM3)
  {
    /* 开启 TIM3 外设时钟，使定时器寄存器可访问 */
    __HAL_RCC_TIM3_CLK_ENABLE();
  }
  else if(tim_baseHandle->Instance==TIM4)
  {
    /* 开启 TIM4 外设时钟，使定时器寄存器可访问 */
    __HAL_RCC_TIM4_CLK_ENABLE();

    /* 配置 TIM4 在处理器侧的中断入口 */
    /* NVIC 是 CPU 的中断控制器。HAL_NVIC_SetPriority 的参数依次是 TIM4 中断号、抢占优先级、子优先级，后两项均为 0。
     * HAL_NVIC_EnableIRQ 允许处理器接收该中断。定时器端的更新中断由主程序启动。
     */
    HAL_NVIC_SetPriority(TIM4_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(TIM4_IRQn);
  }
}
/* PWM 通道配置后调用本函数，先开启 GPIOA 时钟，再把对应引脚设为复用推挽输出，由定时器驱动高低电平。
 * GPIO_SPEED_FREQ_LOW 设置的是引脚输出速度档位，PWM 周期由定时器计数配置决定。
 */
void HAL_TIM_MspPostInit(TIM_HandleTypeDef* timHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(timHandle->Instance==TIM1)
  {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**TIM1 输出通道与引脚的对应关系
    PA8     ------> TIM1_CH1
    PA9     ------> TIM1_CH2
    PA10     ------> TIM1_CH3
    PA11     ------> TIM1_CH4
    */
    GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
  }
  else if(timHandle->Instance==TIM2)
  {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**TIM2 输出通道与引脚的对应关系
    PA15     ------> TIM2_CH1
    */
    GPIO_InitStruct.Pin = GPIO_PIN_15;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* 将 TIM2_CH1 重映射到 PA15。全局 MSP 初始化关闭 JTAG 并保留 SWD，释放 PA15。
     */
    /* AFIO 的 MAPR 同时保存引脚重映射和调试接口配置。SWJ_CFG 读回值不可靠，
       工程 HAL 的重映射宏会将这组位写成保留值。这里先屏蔽两组旧位，
       再一次写入 TIM2 部分重映射和保留 SWD 的配置，其余位保持原值。
       因此尾舵机仍走 PA15，烧录和调试仍可使用 PA13、PA14 上的 SWD。
       CubeMX 重新生成本段后，需核对这处写法是否被覆盖。 */
    MODIFY_REG(AFIO->MAPR, AFIO_MAPR_TIM2_REMAP_Msk | AFIO_MAPR_SWJ_CFG_Msk,
               AFIO_MAPR_TIM2_REMAP_PARTIALREMAP1 | AFIO_MAPR_SWJ_CFG_JTAGDISABLE);

  }

}

/* HAL 反初始化基本定时器时调用此回调。这里关闭外设时钟，并为 TIM4 禁用 NVIC 中断。
 */
void HAL_TIM_Base_MspDeInit(TIM_HandleTypeDef* tim_baseHandle)
{

  if(tim_baseHandle->Instance==TIM1)
  {
    /* 关闭对应定时器的外设时钟 */
    __HAL_RCC_TIM1_CLK_DISABLE();
  }
  else if(tim_baseHandle->Instance==TIM2)
  {
    /* 关闭对应定时器的外设时钟 */
    __HAL_RCC_TIM2_CLK_DISABLE();
  }
  else if(tim_baseHandle->Instance==TIM3)
  {
    /* 关闭对应定时器的外设时钟 */
    __HAL_RCC_TIM3_CLK_DISABLE();
  }
  else if(tim_baseHandle->Instance==TIM4)
  {
    /* 关闭对应定时器的外设时钟 */
    __HAL_RCC_TIM4_CLK_DISABLE();

    /* 关闭 TIM4 在处理器侧的中断入口 */
    HAL_NVIC_DisableIRQ(TIM4_IRQn);
  }
}

