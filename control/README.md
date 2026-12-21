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

## 4.2 控制协议与停止保护

USART2（蓝牙或视觉串口）按原始二进制字节解析，连续收到多个字节时逐个处理。不要发送 ASCII、换行或补零。USART3 语音仍取每帧首字节。

- 同批优先级为 STOP（0x00）、通信故障、立正（0x03）、最新方向（0x05～0x08）、普通动作。普通动作最多排队 8 个，满时丢弃新动作并累计 Robot_Dropped。方向切换清队列，单独收到普通动作也会结束运动并回中后执行。
- USART2 和 NRF24 的前进、后退、左右转建议每 100 ms 重发当前方向。视觉端正常退出前发送 0x00。连续运动失联 500 ms、串口错误或输入溢出会清队列并回中进入 FAULT。用 0x00 或 0x03 解除锁定，等待 STOPPED 再发新动作。语音运动和其他单次动作不要求心跳。
- STOP 清队列并保持 PWM，回中期间忽略新动作。调试观察 Robot_State、CurrentControlSource。回中与转向每隔至少 20 ms 调整最多 9°，依据最后输出的角度，无足底或角度反馈。实机先架空检查转向顺序、停止和断联，再验证负载下稳定性。
- 在 control 目录运行主机测试，执行 `gcc -std=c99 -Itests -IMyDriver tests/robot_test.c MyDriver/Move.c MyDriver/RobotControl.c -o robot_test.exe` 后运行 `.\robot_test.exe`。

## 控制指令

USART3 使用 115200 波特率、8N1，通过 DMA 接收。每次接收事件只取首字节作为指令。发送时使用原始字节，例如前进为单字节 `0x05`。

HC-05 数据串口使用 9600 波特率、8N1，通过 USART2 的空闲中断和 DMA 接收。每次发送一个表中的原始指令字节。

无线控制使用固定 32 字节载荷。第一个字节为有效数据长度 `0x01`，第二个字节为指令，其余字节可填零。有效的无线前进、后退或转向指令会更新超时计时。若 500 ms 内未收到续传、动作仍由无线控制且尚未结束，固件逐步回中并进入 FAULT。

| 指令 | 动作 | 执行方式 |
| --- | --- | --- |
| `0x00` | STOP | 清队列并回中保持 |
| `0x01` | 睡觉 | 1 |
| `0x02` | 蹲下 | 1 |
| `0x03` | 立正 | 回中保持，可解除故障 |
| `0x04` | 趴下 | 1 |
| `0x05` | 前进 | 语音 2 轮，蓝牙和无线持续续传 |
| `0x06` | 后退 | 语音 2 轮，蓝牙和无线持续续传 |
| `0x07` | 左转 | 语音 5 轮，蓝牙和无线持续续传 |
| `0x08` | 右转 | 语音 5 轮，蓝牙和无线持续续传 |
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
- [MyDriver/RobotControl.c](MyDriver/RobotControl.c) 管理状态切换、动作队列和运动超时。
- [MyDriver/Move.c](MyDriver/Move.c) 实现动作状态机，[MyDriver/Servo.c](MyDriver/Servo.c) 输出舵机 PWM。
- [MyDriver/OLED.c](MyDriver/OLED.c) 和 [MyDriver/OLED_Data.c](MyDriver/OLED_Data.c) 提供显示驱动与位图。
- [MyDriver/NRF24L01.c](MyDriver/NRF24L01.c) 实现无线收发和帧解析。
- [Drivers/](Drivers/) 包含 STM32F1 HAL 和 CMSIS。DHT11、BH1750、MPU6050 等驱动源码保存在 [MyDriver/](MyDriver/)，当前 Keil 目标未编入这些驱动。

历史变更见 [CHANGELOG.md](CHANGELOG.md)。
