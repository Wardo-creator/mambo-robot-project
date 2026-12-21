#include "Servo.h"                  // 舵机驱动接口
#include "tim.h"

float Servo_Target[5] = {90,90,90,90,90};

/**
  * 写入定时器的捕获/比较寄存器 CCR。Compare 的单位是计数节拍。
  * TIM1 和 TIM2 的输入时钟均为 72 MHz，预分频后每个节拍为 1 μs。
  * ARR 为 19999，PWM 周期为 20 ms（50 Hz）。当前 PWM1 配置下，占空比为 CCR / (ARR + 1)。
  * 例如写入 1500 会得到约 1.5 ms 的高电平。角度接口通常写入 500～2500。
  */
void PWM_SetCompare1(uint16_t Compare)// TIM1 CH3
{
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, Compare);
}
void PWM_SetCompare2(uint16_t Compare)// TIM1 CH1
{
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, Compare);
}
void PWM_SetCompare3(uint16_t Compare)// TIM1 CH4
{
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, Compare);
}
void PWM_SetCompare4(uint16_t Compare)// TIM1 CH2
{
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, Compare);
}
void PWM_SetCompare5(uint16_t Compare)// TIM2 CH1
{
	__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, Compare);
}

/**
  * 启动 TIM1 通道 1～4 和 TIM2 通道 1 的 PWM 输出，分别用于腿部和尾部舵机。
  * HAL_TIM_PWM_Start 的两个参数是定时器句柄和通道号。
  * main.c 先完成定时器配置，再调用此函数，之后动作模块才能通过角度接口改变输出脉宽。
  */
void Servo_Init(void)
{
	// 启动各定时器通道的 PWM 输出
	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_4);
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
}

/**
  * Angle 为目标角度，单位为度，调用方应传入 0～180。当前实现未做范围限制。
  * 公式将换算后的角度线性映射到 500～2500 μs，90 度对应约 1500 μs。
  * 接口 1 和 3 先做 180 减去输入角度的方向换算。
  * 调用时只更新目标信号，舵机的转动由硬件响应。
  */
void Servo_SetAngle1(float Angle)// TIM1 CH3，反向换算
{
    Servo_Target[0] = Angle;
	Angle = 180 - Angle;
	PWM_SetCompare1(Angle / 180 * 2000 + 500);	// 写入高电平宽度对应的计数值
}
void Servo_SetAngle2(float Angle)// TIM1 CH1
{
    Servo_Target[1] = Angle;
	PWM_SetCompare2(Angle / 180 * 2000 + 500);	// 写入高电平宽度对应的计数值
}
void Servo_SetAngle3(float Angle)// TIM1 CH4，反向换算
{
    Servo_Target[2] = Angle;
	Angle = 180 - Angle;
	PWM_SetCompare3(Angle / 180 * 2000 + 500);	// 写入高电平宽度对应的计数值
}
void Servo_SetAngle4(float Angle)// TIM1 CH2
{
    Servo_Target[3] = Angle;
	PWM_SetCompare4(Angle / 180 * 2000 + 500);	// 写入高电平宽度对应的计数值
}
void Servo_SetAngle5(float Angle)// TIM2 CH1，尾舵机
{
    Servo_Target[4] = Angle;
	PWM_SetCompare5(Angle / 180 * 2000 + 500);	// 写入高电平宽度对应的计数值
}

/**
  * HAL_TIM_GET_COMPARE 读取指定定时器通道的 CCR，再由整数公式反算角度。
  * 返回值来自 PWM 设置，表示输出对应的角度估算，硬件实际位置没有反馈到这里。
  * 读取 1～5 依次使用 TIM1 CH2、CH1、CH3、CH4 和 TIM2 CH1。
  * 读取 1、3、4 与同编号设置接口的通道不同，读取公式也没有反转方向。
  * 计算适用于 500～2500 的有效 CCR，启动配置的初始 CCR 为 0。
  */
uint8_t Servo_GetAngle1(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_2) - 500) * 180 / 2000;
}
uint8_t Servo_GetAngle2(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_1) - 500) * 180 / 2000; 
}
uint8_t Servo_GetAngle3(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_3) - 500) * 180 / 2000;
}
uint8_t Servo_GetAngle4(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_4) - 500) * 180 / 2000;
}
uint8_t Servo_GetAngle5(void)
{
	return (__HAL_TIM_GET_COMPARE(&htim2, TIM_CHANNEL_1) - 500) * 180 / 2000;
}

