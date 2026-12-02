/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 主程序
  ******************************************************************************
  */
/* USER CODE END Header */
/* CubeMX 生成的头文件提供 HAL 接口、板级引脚定义和各外设初始化声明。
 * DMA（直接存储器访问）可由硬件把串口收到的字节搬到内存，省去 CPU 逐字节搬运。
 * UART（通用异步收发器）用于串口通信。本工程使用 USART3 的异步模式接收命令。
 */
/* 头文件 ------------------------------------------------------------------*/
#include "main.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* 私有头文件 ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* OLED.h 提供屏幕绘图、刷新接口及图案声明，servo.h 提供舵机接口。
 * Move.h 提供动作枚举、运动控制接口和表情状态 Face_Mode 的声明。
 * 其余标准库头文件提供格式化 I/O、时间和通用工具接口。
 */
#include "stdio.h"
#include "OLED.h"
#include "servo.h"
#include "Move.h"
#include "spi.h"
#include "NRF24L01.h"
#include <time.h>
#include <stdlib.h>
/* OLED_Slow_Down 由 TIM4 定时器中断累加。定时器中断是硬件到达设定周期后通知 CPU 执行的处理。
 * display_buf 和 buf 是两个 32 字节字符数组，当前文件没有读写它们。
 * rx_data 是 USART3 接收 DMA 写入的 256 字节缓冲区。
 */
uint16_t OLED_Slow_Down = 0;
char display_buf[32];
char buf[32];

uint8_t rx_data[256] = {0};// 串口接收缓冲区
/* USER CODE END Includes */

/* 私有类型定义 -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* 私有常量定义 ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* 私有宏定义 -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* 私有变量 ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* 私有函数声明 -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* 私有用户代码 ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#if defined(NRF24_ECHO_TEST) || defined(NRF24_CONTROL_LED_TEST)
/* 常见蓝板的 PC13 板载 LED 为低电平点亮。每两秒重复一组闪灯，
   组内每 300 ms 一闪。状态变化时立刻从新的一组开始。 */
static void ShowRadioStatus(uint8_t flashes)
{
    static uint8_t previous;
    static uint32_t phaseStarted;
    uint32_t now = HAL_GetTick();
    uint32_t elapsed = now - phaseStarted;

    if (flashes != previous || elapsed >= 2000U)
    {
        previous = flashes;
        phaseStarted = now;
        elapsed = 0U;
    }
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13,
                      elapsed < flashes * 300U && elapsed % 300U < 120U
                      ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static void InitRadioStatusLED(void)
{
    GPIO_InitTypeDef led = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
    led.Pin = GPIO_PIN_13;
    led.Mode = GPIO_MODE_OUTPUT_PP;
    led.Pull = GPIO_NOPULL;
    led.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &led);
}
#endif

#if defined(NRF24_ECHO_TEST)
volatile uint32_t NRF24_EchoRxCount;
volatile uint32_t NRF24_EchoTxCount;
volatile uint32_t NRF24_EchoBadLength;
volatile HAL_StatusTypeDef NRF24_EchoTxResult = HAL_BUSY;

static void RunRadioEchoTest(void)
{
    uint8_t packet[NRF24_PAYLOAD_SIZE];
    uint8_t flashes = 1U;

    MX_GPIO_Init();
    InitRadioStatusLED();
    MX_SPI1_Init();
    HAL_Delay(120); /* 给无线模块留出上电复位时间。 */
    (void)NRF24_Init();

    while (1)
    {
        /* 1 闪：模块离线；2 闪：在线等包；3 闪：包长度异常；
           4 闪：收到有效包但回传失败；5 闪：回传获得无线应答。 */
        ShowRadioStatus(NRF24_Online ? (flashes == 1U ? 2U : flashes) : 1U);
        if (NRF24_ReceiveFrame(packet) != HAL_OK)
        {
            HAL_Delay(1);
            continue;
        }
        if (packet[0] == 0U || packet[0] >= NRF24_PAYLOAD_SIZE)
        {
            ++NRF24_EchoBadLength;
            flashes = 3U;
            continue;
        }

        ++NRF24_EchoRxCount;
        /* 等电脑侧模块完成发包并切回接收，再原样发送整个透传帧。 */
        HAL_Delay(15);
        flashes = 4U;
        NRF24_EchoTxResult = NRF24_StartTransmitFrame(packet);
        if (NRF24_EchoTxResult == HAL_OK)
        {
            do
            {
                HAL_Delay(1);
                NRF24_EchoTxResult = NRF24_PollTransmit();
            } while (NRF24_EchoTxResult == HAL_BUSY);
            if (NRF24_EchoTxResult == HAL_OK)
            {
                ++NRF24_EchoTxCount;
                flashes = 5U;
            }
        }
    }
}
#endif

/* 主循环每轮都检查刷新条件，累计超过 100 个 TIM4 节拍才刷新一次，通常约 101 ms。
 * Face_Mode 由串口命令和部分动作步骤更新，决定下一次刷新选用的表情。
 * OLED_Clear 清空显存，OLED_ShowImage 从左上角 (0, 0) 写入 128×64 像素的位图。
 * 最后由 OLED_Update 将显存发送到屏幕。这样定时器中断只需计数，绘图和屏幕通信留在主循环。
 */
void OLED_Proc(void){
	if(OLED_Slow_Down <= 100) return;
	OLED_Slow_Down = 0;
	
	/*图案处理*/
	switch(Face_Mode)
	{
		case 0:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_sleep);//睡觉
		break;
		
		case 1:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_stare);//Ω
		break;
		
		case 2:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_happy);//><
		break;
		
		case 3:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_mania);//火火火
		break;
		
		case 4:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_very_happy);//非常快乐
		break;
		
		case 5:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_eyes);//眼睛
		break;
		
		case 6:
			OLED_Clear();
			OLED_ShowImage(0,0,128,64,Face_hello);//神奇的小表情
		break;
	}
	OLED_Update();
}


/* 回调函数由 HAL 在对应事件发生时调用。TIM4 的中断入口把定时器句柄交给 HAL_TIM_IRQHandler，
 * HAL 处理更新中断后调用本函数。htim 指向触发事件的定时器句柄，只有 TIM4 才为 OLED 计数。
 * TIM4 的 72 MHz 时钟先除以 7200，计数 10 个节拍产生一次更新中断，周期为 1 ms。
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
    if(htim->Instance == htim4.Instance){  // 1毫秒定时器
		OLED_Slow_Down++;
	}
}

/* 语音中断只覆盖单槽邮箱。主循环原子取走最新字节，再统一更新动作和表情。 */
static volatile uint8_t voicePending;
static volatile uint8_t voiceByte;
static uint8_t lastCommand;
static uint8_t radioOwnsMotion;
static uint32_t lastRadioCommandAt;
#define RADIO_TIMEOUT_MS 500U

static uint8_t TakeVoiceCommand(uint8_t *command)
{
    uint32_t mask = __get_PRIMASK();
    uint8_t pending;

    __disable_irq();
    pending = voicePending;
    if (pending)
    {
        *command = voiceByte;
        voicePending = 0U;
    }
    __set_PRIMASK(mask);
    return pending;
}

static uint8_t IsMotionCommand(uint8_t command)
{
    return (command >= 0x05U && command <= 0x08U);
}

static uint8_t IsValidCommand(uint8_t command)
{
    return (command >= 0x01U && command <= 0x09U) ||
           (command >= 0x10U && command <= 0x12U);
}

static void ApplyCommand(uint8_t cmd, uint8_t wireless)
{
    /* 即使不重启动作，也要更新控制来源并给有效无线运动命令续期。
       语音接管后，旧的无线超时不会取消语音动作。 */
    radioOwnsMotion = wireless && IsMotionCommand(cmd);
    if (radioOwnsMotion)
        lastRadioCommandAt = HAL_GetTick();

    if (cmd == lastCommand && Move_IsBusy())
        return;
    lastCommand = cmd;

    switch (cmd) {
        case 0x01: Face_Mode=0;		Move_Start_Continuous(MOVE_SLEEP, 1); 				break;   // 编号 1，识别命令词“睡觉”，语音回复“晚安，玛卡巴卡”
        case 0x02: Face_Mode=1; 	Move_Start_Continuous(MOVE_DunXia, 1); 				break;   // 编号 2，识别命令词“蹲下”，语音回复“知道了”
        case 0x03: Face_Mode=5;	 	Move_Start_Continuous(MOVE_STAND, 1); 				break;   // 编号 3，识别命令词“立正”，语音回复“我立了”
        case 0x04: Face_Mode=1; 	Move_Start_Continuous(MOVE_PaXia, 1); 				break;   // 编号 4，识别命令词“趴下”，语音回复“你搁这训狗呢”
        case 0x05: Face_Mode=2; 	Move_Start_Continuous(MOVE_FORWARD, 2); 			break;   // 编号 5，识别命令词“前进”，语音回复“我他妈创死你”
        case 0x06: Face_Mode=2; 	Move_Start_Continuous(MOVE_BEHIND, 2); 				break;   // 编号 6，识别命令词“后退”，语音回复“请注意倒车，坦克是没有后视镜的”
        case 0x07: Face_Mode=2; 	Move_Start_Continuous(MOVE_LEFT, 5);			 	break;   // 编号 7，识别命令词“左转”，语音回复“曼波左转”
        case 0x08: Face_Mode=2; 	Move_Start_Continuous(MOVE_RIGHT, 5); 				break;   // 编号 8，识别命令词“右转”，语音回复“曼波右转”
        case 0x09: Face_Mode=2;	 	Move_Start_Continuous(MOVE_SHAKE_QIANHOU, 1); 		break;   // 编号 9，识别命令词“摇摆”，语音回复“曼波傻笑”
        case 0x10: Face_Mode=4; 	Move_Start_Continuous(MOVE_FAST_SHAKE_QIANHOU, 1); 	break;   // 编号 10，识别命令词“加速”，语音回复“wow”
        case 0x11: Face_Mode=4; 	Move_Start_Continuous(MOVE_FAST_SHAKE_QIANHOU, 1); 	break;   // 编号 11，识别命令词“摇摆加速”，语音回复“欧耶”
        case 0x12: Face_Mode=2;		Move_Start_Continuous(MOVE_WAG_TAIL, 1);			break;   // 编号 12，识别命令词“摇尾巴”，语音回复“哈基米”
        default:   Move_Stop(); 														break;  // 未知命令，停止所有动作
    }

}

static void ProcessCommands(void)
{
    uint8_t command;
    uint8_t pending = TakeVoiceCommand(&command);
    uint8_t wireless = 0U;
    uint8_t received;

    /* 先采集已挂起的语音，再按 FIFO 顺序读取至多三包。
       无线包无到达时间戳，按主循环观察顺序择新。
       轮询期间新到的语音最后采集，避免被这一轮无线数据覆盖。 */
    /* 与回显测试一样给空闲 FIFO 查询留出间隔，避免主循环反复占用 SPI。
       每次最多读三个包；语音和 OLED 流程仍每轮运行。 */
    static uint32_t lastRadioPoll;
    uint32_t now = HAL_GetTick();
#if defined(NRF24_CONTROL_LED_TEST)
    uint32_t rxBefore = NRF24_RxCount;
    uint32_t badBefore = NRF24_RxBadLength;
#endif
    if (NRF24_Online && (uint32_t)(now - lastRadioPoll) >= 1U)
    {
        lastRadioPoll = now;
        for (uint8_t i = 0; i < 3U && NRF24_Receive(&received) == HAL_OK; ++i)
        {
            if (IsValidCommand(received))
            {
                command = received;
                wireless = 1U;
                pending = 1U;
            }
        }
    }
#if defined(NRF24_CONTROL_LED_TEST)
    /* 默认等候有效命令；保留最近一次有效无线命令的仲裁结果。 */
    static uint8_t controlFlashes = 2U;
    if (wireless)
        controlFlashes = 3U;
    else if (NRF24_RxBadLength != badBefore)
        controlFlashes = 5U; /* 已收包，但包内不止一个有效字节或长度为零。 */
    else if (NRF24_RxCount != rxBefore)
        controlFlashes = 6U; /* 已收单字节，但不在动作指令表中。 */
#endif
    if (TakeVoiceCommand(&received))
    {
        command = received;
        wireless = 0U;
        pending = 1U;
    }
    if (pending)
        ApplyCommand(command, wireless);

#if defined(NRF24_CONTROL_LED_TEST)
    if (wireless)
        controlFlashes = 4U;
    ShowRadioStatus(NRF24_Online ? controlFlashes : 1U);
#endif

    if (radioOwnsMotion && HAL_GetTick() - lastRadioCommandAt >= RADIO_TIMEOUT_MS)
    {
        radioOwnsMotion = 0U;
        if (Move_IsBusy())
        {
            /* 停止步态，复用原有站立命令回到中立姿态，保持舵机 PWM。 */
            ApplyCommand(0x03U, 0U);
        }
    }
}

/* USART3 空闲或 DMA 接收完成事件。应用仍只读取每轮接收的首字节。 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == USART3)
    {
        if (Size > 0) {
            voiceByte = rx_data[0];
            voicePending = 1U;
        }
        /* USART3 接收使用普通 DMA 模式，本轮结束后需用同一缓冲区重新启动接收。
         * 每次启动后关闭 DMA_IT_HT（传输过半中断），保留串口空闲和 DMA 传输完成事件。
         */
        HAL_UARTEx_ReceiveToIdle_DMA(&huart3, rx_data, sizeof(rx_data));// 重新启动接收
        __HAL_DMA_DISABLE_IT(huart3.hdmarx, DMA_IT_HT);
    }
}


/* USER CODE END 0 */

/**
  * @brief  应用程序入口。
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* 微控制器配置--------------------------------------------------------*/

  /* 复位外设，初始化 Flash 接口和 SysTick。 */
  /* HAL_Init 初始化 HAL 基础设施，默认用 SysTick 提供毫秒节拍。
   * 启动等待 HAL_Delay 和动作计时 HAL_GetTick 都依赖这个节拍。
   */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* 配置系统时钟 */
  /* 先配置系统和外设总线时钟，随后各外设才能按设定的波特率、计数周期工作。
   */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
#if defined(NRF24_ECHO_TEST)
  /* 独立验证双向无线链路。保留 72 MHz 时钟，跳过 OLED 和舵机初始化。 */
  RunRadioEchoTest();
#endif

#if defined(OLED_72MHZ_TEST)
  /* 复用上面的 72 MHz 时钟配置。只初始化 OLED 所需的 GPIO，
     不启动舵机、串口 DMA 或应用定时器。每秒刷新，方便抓取波形。 */
  MX_GPIO_Init();
  HAL_Delay(500);
  OLED_Init();
  OLED_Clear();
  OLED_ShowString(0, 0, "OLED 72 MHz OK", OLED_8X16);
  while (1)
  {
    OLED_Update();
    HAL_Delay(1000);
  }
#endif

  /* USER CODE END SysInit */

  /* 初始化所有已配置的外设 */
  /* 初始化 GPIO 和 DMA 中断，再配置 TIM4 与 USART3。USART3 初始化会把接收 DMA 句柄关联到串口。
   * TIM1 和 TIM2 配置舵机所需的 PWM（脉宽调制，即输出周期固定、有效脉宽可变的脉冲）。
   * TIM3 配置为基本计时用途，工程的 DHT11 驱动用它进行微秒延时。
   */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM4_Init();
  MX_USART3_UART_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  
	/* 启动阶段允许阻塞等待。HAL_Delay 的参数单位为毫秒，先等待供电稳定，
	 * 再由 OLED_Init 初始化屏幕，将两张 64×64 图并排画入显存并刷新，随后保留开机画面约 3 秒。
	 */
	HAL_Delay(500);//等待屏幕供电稳定
		
	OLED_Init();  // OLED屏幕初始化
	
	OLED_Clear();
	OLED_ShowImage(0, 0, 64, 64, PDX);
	OLED_ShowImage(64, 0, 64, 64, Liu);
	OLED_Update();
	
	HAL_Delay(3000);
	
	/* Servo_Init 通过 HAL_TIM_PWM_Start 启动 TIM1 的四个通道和 TIM2 的通道 1。
	 * 该 HAL 函数的参数为定时器句柄和通道号，这里对应四条腿和尾巴的舵机。
	 * Move_Init 将运动状态机置为空闲。状态机用当前动作、步骤和计时状态记录执行进度。
	 * 随后登记一次睡觉动作。进入主循环后，Move_Process 才会按步骤调用舵机接口，
	 * 把目标角度转换为 PWM 脉宽。先启动 PWM，后续写入的角度才会反映到输出信号。
	 */
	Servo_Init();// 初始化舵机
	Move_Init();
    Move_Start_Continuous(MOVE_SLEEP, 1);

#if defined(NRF24_CONTROL_LED_TEST)
    InitRadioStatusLED();
#endif
    /* 无线初始化失败也继续启用语音和 OLED。 */
    MX_SPI1_Init();
    (void)NRF24_Init();

	/* 启动 USART3 的首次接收。三个参数分别是串口句柄、DMA 写入的缓冲区和容量（256 字节）。
	 * 即使收到的数据不足 256 字节，串口线检测到空闲也能通知应用处理本轮接收。
	 */
	HAL_UARTEx_ReceiveToIdle_DMA(&huart3, rx_data, sizeof(rx_data));// 接收不定长数据
	__HAL_DMA_DISABLE_IT(huart3.hdmarx, DMA_IT_HT);// 关闭DMA传输过半中断
	
	/* HAL_TIM_Base_Start_IT 用 htim4 启动基本计数及更新中断，之后 OLED 才有独立的刷新节拍。
	 */
	HAL_TIM_Base_Start_IT(&htim4);  // 开启定时器4定时中断
  /* USER CODE END 2 */

  /* 主循环 */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  /* 每轮先检查表情刷新，再推进动作。空闲时 Move_Process 直接返回，有任务时按当前动作分派。
	   * 各动作按状态机步骤执行，用 HAL_GetTick 检查步间等待是否结束，等待期间把控制权交回主循环。
	   * 因此步间等待不会拖住表情检查，USART3 接收和 TIM4 计数也由各自的中断处理。
	   */
	  /* 非阻塞式处理各个任务 */
      ProcessCommands();
	  OLED_Proc();         // OLED显示处理
	  Move_Process();      // 运动控制处理
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief 配置系统时钟。
  * @retval 无返回值
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** 根据 RCC_OscInitTypeDef 结构体中的参数
  * 初始化 RCC 振荡器。
  */
  /* RCC 管理振荡器和时钟分配。HSE 是外部高速时钟，HSI 是内部高速时钟，PLL 用于倍频。
   * 工程配置的 HSE 为 8 MHz，经 1 分频和 PLL 9 倍频得到 72 MHz。HSI 也保持开启。
   * HAL_RCC_OscConfig 接收这组振荡器参数，若配置失败则进入 Error_Handler。
   */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** 初始化 CPU、AHB 和 APB 总线时钟。
  */
  /* 选择 PLL 作为 SYSCLK，AHB 不分频得到 HCLK 72 MHz，APB1 分频得到 PCLK1 36 MHz，
   * APB2 不分频得到 PCLK2 72 MHz。USART3 使用 APB1 时钟，APB1 分频后其定时器时钟为 PCLK1 的两倍。
   * HAL_RCC_ClockConfig 接收总线时钟配置，FLASH_LATENCY_2 为 72 MHz 下设置两个 Flash 等待周期。
   */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  发生错误时调用此函数。
  * @retval 无返回值
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* 可在此处添加代码以报告 HAL 返回的错误状态。 */
  /* 初始化失败进入此处后，__disable_irq 关闭 CPU 的可屏蔽中断，随后停在死循环，
   * 便于调试时查看失败调用。该处理本身没有关闭外设输出或重启系统。
   */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  报告 assert_param 断言失败所在的
  *         源文件名和行号。
  * @param  file：指向源文件名的指针。
  * @param  line：assert_param 断言失败的源代码行号。
  * @retval 无返回值
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* 可在此处添加代码以报告源文件名和行号，
     例如 printf("参数值错误：文件 %s，第 %d 行\r\n", file, line) */
  /* 仅启用 USE_FULL_ASSERT 时编译此函数。HAL 参数断言失败时可传入源文件名和行号，
   * 当前函数体没有额外的上报操作。
   */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
