# 曼波机器狗 STM32 控制端

控制端运行在 STM32F103C8 上，使用 STM32 HAL。固件接收语音模块、HC-05 蓝牙模块和 nRF24L01 无线模块的指令，驱动 5 路舵机并更新 128×64 OLED 表情。上电显示开机画面，随后执行睡觉动作。主循环处理命令并逐步推进动作状态机。

## 编译和烧录

1. 在 Keil MDK-ARM 中打开 [Project.uvprojx](MDK-ARM/Project.uvprojx)，使用工程目标 `Project` 和 Arm Compiler 6。
2. 执行 Build，生成的 HEX 文件位于 `MDK-ARM/Project/Project.hex`。
3. 通过 SWD 连接控制板（PA13 为 SWDIO，PA14 为 SWCLK），在 Keil 中配置所用调试器后下载固件。

[Project.ioc](Project.ioc) 保存 STM32CubeMX 外设配置，系统时钟为 72 MHz。接线前可结合 [硬件目录](../hardware/) 核对实际板卡。

## 外设接线

| 外设 | STM32 接口 |
| --- | --- |
| 四路腿部舵机 | TIM1 CH1–CH4，依次为 PA8、PA9、PA10、PA11 |
| 尾部舵机 | TIM2 CH1，PA15 |
| OLED | 软件 I²C，PB8 为 SCL，PB9 为 SDA |
| 语音模块 | USART3，PB10 为 TX，PB11 为 RX |
| HC-05 蓝牙模块 | USART2，PA2 为 TX，PA3 为 RX |
| nRF24L01 | SPI1，PB3 为 SCK，PB4 为 MISO，PB5 为 MOSI，PA6 为 CSN，PA7 为 CE |

## 控制指令

USART3 使用 115200 波特率、8N1，通过 DMA 接收。每次接收事件只取首字节作为指令。发送时使用原始字节，例如前进为单字节 `0x05`。

HC-05 数据串口使用 9600 波特率、8N1，通过 USART2 的空闲中断和 DMA 接收。每次发送一个表中的原始指令字节。

无线控制使用固定 32 字节载荷。第一个字节为有效数据长度 `0x01`，第二个字节为指令，其余字节可填零。有效的无线前进、后退或转向指令会更新超时计时。若 500 ms 内未收到续传、动作仍由无线控制且尚未结束，固件切换到立正姿态。

| 指令 | 动作 | 执行次数 |
| --- | --- | --- |
| `0x01` | 睡觉 | 1 |
| `0x02` | 蹲下 | 1 |
| `0x03` | 立正 | 1 |
| `0x04` | 趴下 | 1 |
| `0x05` | 前进 | 2 |
| `0x06` | 后退 | 2 |
| `0x07` | 左转 | 5 |
| `0x08` | 右转 | 5 |
| `0x09` | 前后摇摆 | 1 |
| `0x10`、`0x11` | 快速前后摇摆 | 1 |
| `0x12` | 摇尾巴 | 1 |

## 调试选项

- `BLUETOOTH_CONTROL_LED_TEST`：当前 Keil 工程默认启用。在正常控制流程中通过 LED 指示蓝牙接收状态。
- `BLUETOOTH_ECHO_TEST`：进入蓝牙回显测试，通过 DMA 原样发回收到的数据。
- `NRF24_CONTROL_LED_TEST`：初始化无线模块并在正常控制流程中通过 LED 指示接收状态。
- `NRF24_ECHO_TEST`：进入无线回显测试，将接收的载荷发回发送端。
- `OLED_72MHZ_TEST`：进入 OLED 单项测试，显示 `OLED 72 MHz OK`。

## 源码导航

- [Core/Src/main.c](Core/Src/main.c) 负责初始化、命令处理、动作调度和表情切换。
- [Core/Src/usart.c](Core/Src/usart.c) 配置 USART2 蓝牙串口和 USART3 语音串口。
- [MyDriver/Move.c](MyDriver/Move.c) 实现动作状态机，[MyDriver/Servo.c](MyDriver/Servo.c) 输出舵机 PWM。
- [MyDriver/OLED.c](MyDriver/OLED.c) 和 [MyDriver/OLED_Data.c](MyDriver/OLED_Data.c) 提供显示驱动与位图。
- [MyDriver/NRF24L01.c](MyDriver/NRF24L01.c) 实现无线收发和帧解析。
- [Drivers/](Drivers/) 包含 STM32F1 HAL 和 CMSIS。DHT11、BH1750、MPU6050 等驱动源码保存在 [MyDriver/](MyDriver/)，当前 Keil 目标未编入这些驱动。

历史变更见 [CHANGELOG.md](CHANGELOG.md)。
