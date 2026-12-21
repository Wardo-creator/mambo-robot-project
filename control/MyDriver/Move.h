#ifndef __MOVE_H
#define __MOVE_H

#include "main.h"

typedef enum {
    MOVE_IDLE = 0,
    MOVE_SLEEP,           	// 睡觉
	MOVE_DunXia,			// 蹲下
    MOVE_STAND,             // 站立
    MOVE_PaXia,             // 趴下
    MOVE_FORWARD,           // 前进
	MOVE_BEHIND,			// 后退
    MOVE_LEFT,              // 左转
    MOVE_RIGHT,             // 右转
    MOVE_SHAKE_QIANHOU,     // 前后摇摆
    MOVE_FAST_SHAKE_QIANHOU,// 快速前后摇摆
    MOVE_WAG_TAIL,          // 摇尾巴
} MoveState_t;

// 状态机用动作类型和步骤编号保存执行进度。
typedef struct {
    MoveState_t current_state;  // 当前动作类型
    uint8_t step;               // 当前动作步骤，从 0 开始
    uint32_t last_time;         // 上次计时基准，由 HAL_GetTick 提供
    uint32_t delay_ms;          // 步骤之间的等待时间，单位为毫秒
    uint8_t repeat_count;       // 当前实现只清零此字段，整轮次数由下方两个字段管理
    uint8_t is_busy;            // 动作执行标志，非 0 表示正在执行
    uint8_t target_repeats;     // 目标轮数，0 表示连续，1 表示单次，大于 1 表示指定轮数
    uint8_t completed_repeats;  // 已完成的整轮数，有限次数模式下累计
} MoveControl_t;

// 共享状态与对外接口。
// 运动模块共享的状态，由 Move.c 定义。
extern MoveControl_t g_move_ctrl;
// 前进、后退和转向的步间等待，单位为毫秒。
extern int movedelay;
// 当前表情编号，供 main.c 的 OLED 刷新读取。
extern uint8_t Face_Mode;

// 共享状态与对外接口。
void Move_Init(void);                                           // 初始化运动状态，通常在 Servo_Init 之后调用
void Move_Start_Continuous(MoveState_t state, uint8_t times);   // 登记动作及轮数，新命令会从第 0 步开始
void Move_Stop(void);                                           // 让运动状态回到空闲，舵机 PWM 继续输出
uint8_t Move_IsBusy(void);                                      // 返回当前忙标志
uint8_t Move_CenterStep(void);
void Move_Process(void);                                        // 在主循环中反复调用，按时间和步骤推进动作

#endif 
