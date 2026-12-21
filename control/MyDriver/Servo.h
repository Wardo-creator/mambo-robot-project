#ifndef __SERVO_H
#define __SERVO_H
#include "main.h"  

extern float Servo_Target[5];
void Servo_Init(void);// 在定时器初始化后启动五路 PWM 输出
/* Angle 单位为度，输入范围为 0～180。编号 1～4 控制腿部，5 控制尾部。
 * 编号 1 和 3 做反向换算。具体定时器通道见 Servo.c。
 */
void Servo_SetAngle1(float Angle);
void Servo_SetAngle2(float Angle);
void Servo_SetAngle3(float Angle);
void Servo_SetAngle4(float Angle);
void Servo_SetAngle5(float Angle);
/* 从 PWM 比较值估算整数角度。读取通道和方向与设置接口的差异见 Servo.c。 */
uint8_t Servo_GetAngle1(void);
uint8_t Servo_GetAngle2(void);
uint8_t Servo_GetAngle3(void);
uint8_t Servo_GetAngle4(void);
uint8_t Servo_GetAngle5(void);

#endif
