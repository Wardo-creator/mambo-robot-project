#include "Move.h"
#include "servo.h"

/* 运动模块把动作拆成多个步骤，每次由主循环调用 Move_Process 推进。
 * 上电先用 Servo_Init 启动舵机 PWM，再用 Move_Init 初始化状态；启动命令只登记动作。
 * 动作步骤调用 Servo_SetAngle1～5，舵机驱动将目标角度换算为 PWM 脉宽。
 * Face_Mode 由串口命令和部分动作步骤共同更新，OLED 刷新时读取它。
 */
// 全局变量
MoveControl_t g_move_ctrl;  // 全局运动控制结构体
int movedelay = 150;        // 动作间隔时间(单位:ms)
uint8_t Face_Mode = 0;  // 定义并初始化变量

// ==================== 基础控制函数 ====================

// 初始化运动控制
void Move_Init(void) {
    g_move_ctrl.current_state = MOVE_IDLE;
    g_move_ctrl.step = 0;
    g_move_ctrl.last_time = 0;
    g_move_ctrl.delay_ms = 0;
    g_move_ctrl.repeat_count = 0;
    g_move_ctrl.is_busy = 0;
    g_move_ctrl.target_repeats = 0;
    g_move_ctrl.completed_repeats = 0;
}

/* 接到新命令时，从步骤 0 开始并重置执行次数和计时基准。
 * 这里不写舵机角度，delay_ms 也沿用此前的值，直到动作步骤重新设置。
 */
// 启动动作: times=0连续模式, times=1单次, times>1指定次数
void Move_Start_Continuous(MoveState_t state, uint8_t times) {
    g_move_ctrl.current_state = state;
    g_move_ctrl.step = 0;
    g_move_ctrl.last_time = HAL_GetTick();
    g_move_ctrl.is_busy = (state != MOVE_IDLE);
    g_move_ctrl.repeat_count = 0;
    g_move_ctrl.target_repeats = times;
    g_move_ctrl.completed_repeats = 0;
}

/* 切换到空闲后，主循环不再推进动作。此函数不关闭 PWM，也不改写最后一次输出的舵机角度。
 */
// 停止当前动作
void Move_Stop(void) {
    g_move_ctrl.current_state = MOVE_IDLE;
    g_move_ctrl.step = 0;
    g_move_ctrl.is_busy = 0;
    g_move_ctrl.target_repeats = 0;
    g_move_ctrl.completed_repeats = 0;
}

// 检查是否正在执行动作
uint8_t Move_IsBusy(void) {
    return g_move_ctrl.is_busy;
}
/* HAL_GetTick 返回毫秒节拍。用无符号差值计算经过时间，跨节拍计数回绕时也可比较。
 * 未到时间就立即返回；到时间时更新时间基准，供下一步计时。最早执行时机还取决于主循环何时再次调用。
 */
// 检查是否到达延时时间
static uint8_t Check_Delay(void) {
    if (HAL_GetTick() - g_move_ctrl.last_time >= g_move_ctrl.delay_ms) {
        g_move_ctrl.last_time = HAL_GetTick();
        return 1;
    }
    return 0;
}

/* 只有整套动作走完才调用此函数。有限次数模式累计完成轮数，剩余轮次从步骤 0 开始。
 * 连续模式直接回到步骤 0。部分动作另外判断何时恢复表情，连续模式下也可能触发表情更新。
 */
// 统一的循环检查函数
static void Check_Repeat_And_Continue(void) {
    if (g_move_ctrl.target_repeats == 0) {// 连续模式:一直重复
        g_move_ctrl.step = 0;
        g_move_ctrl.repeat_count = 0;
    } else {// 指定次数模式
        g_move_ctrl.completed_repeats++;
        if (g_move_ctrl.completed_repeats < g_move_ctrl.target_repeats) {
            g_move_ctrl.step = 0;
            g_move_ctrl.repeat_count = 0;
        } else {
            Move_Stop();  // 达到指定次数,停止
        }
    }
}

// ==================== 动作处理函数 ====================

/* 先把四个腿部舵机设为 90 度，再通过下一步的计时检查等待 500 ms。
 */
// 站立动作
static void Process_Stand(void) {
    switch (g_move_ctrl.step) {
        case 0:	Servo_SetAngle1(90);	Servo_SetAngle2(90);	Servo_SetAngle3(90);	Servo_SetAngle4(90);	g_move_ctrl.delay_ms = 500;g_move_ctrl.step++;	break;
        case 1:	if (Check_Delay())  	Check_Repeat_And_Continue();	break;
    }
}

/* 两组腿部舵机依次改变角度、回到 90 度，步间时间取 movedelay。
 * 第 8 步将尾巴设为 90 度，并检查是否需要再执行一轮。
 */
// 前进动作
static void Process_Forward(void) {
    if (!Check_Delay()) return;
    
    switch (g_move_ctrl.step) {
        case 0:	Servo_SetAngle2(45);        Servo_SetAngle3(45);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 1:	Servo_SetAngle1(135);       Servo_SetAngle4(135);       g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 2:	Servo_SetAngle2(90);        Servo_SetAngle3(90);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 3:	Servo_SetAngle1(90);        Servo_SetAngle4(90);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 4:	Servo_SetAngle1(45);        Servo_SetAngle4(45);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 5:	Servo_SetAngle2(135);       Servo_SetAngle3(135);       g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 6:	Servo_SetAngle1(90);        Servo_SetAngle4(90);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 7:	Servo_SetAngle2(90);        Servo_SetAngle3(90);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 8:	Servo_SetAngle5(90);	if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

/* 分组和回中顺序与前进相同，交换步态中的 45 度和 135 度目标角度。
 */
// 后退动作
static void Process_Behind(void) {
    if (!Check_Delay()) return;
    
    switch (g_move_ctrl.step) {
        case 0:	Servo_SetAngle2(135);        Servo_SetAngle3(135);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 1:	Servo_SetAngle1(45);         Servo_SetAngle4(45);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 2:	Servo_SetAngle2(90);         Servo_SetAngle3(90);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 3:	Servo_SetAngle1(90);         Servo_SetAngle4(90);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 4:	Servo_SetAngle1(135);        Servo_SetAngle4(135);        g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 5:	Servo_SetAngle2(45);         Servo_SetAngle3(45);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 6:	Servo_SetAngle1(90);         Servo_SetAngle4(90);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 7:	Servo_SetAngle2(90);         Servo_SetAngle3(90);         g_move_ctrl.delay_ms = movedelay;    g_move_ctrl.step++; break;
        case 8:	if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

/* 先调整舵机 1 和 4，再调整舵机 2 和 3，随后按相同的分组顺序回中。
 */
// 左转动作
static void Process_Left(void) {
    if (!Check_Delay()) return;
	
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle1(45); 	Servo_SetAngle4(135);	 g_move_ctrl.delay_ms = movedelay; g_move_ctrl.step++; break;
        case 1: Servo_SetAngle2(45); 	Servo_SetAngle3(135); 	 g_move_ctrl.delay_ms = movedelay; g_move_ctrl.step++; break;
        case 2: Servo_SetAngle1(90);	 Servo_SetAngle4(90);	 g_move_ctrl.delay_ms = movedelay; g_move_ctrl.step++; break;
        case 3: Servo_SetAngle2(90); 	Servo_SetAngle3(90);	 g_move_ctrl.delay_ms = movedelay; g_move_ctrl.step++; break;
        case 4: if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

/* 使用与左转相同的目标角度，但先调整舵机 2 和 3，再调整舵机 1 和 4。
 */
// 右转动作
static void Process_Right(void) {
    if (!Check_Delay()) return;
	
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle2(45); 	Servo_SetAngle3(135); 	g_move_ctrl.delay_ms = movedelay; 	g_move_ctrl.step++; break;
        case 1: Servo_SetAngle1(45); 	Servo_SetAngle4(135); 	g_move_ctrl.delay_ms = movedelay; 	g_move_ctrl.step++; break;
        case 2: Servo_SetAngle2(90); 	Servo_SetAngle3(90); 	g_move_ctrl.delay_ms = movedelay; 	g_move_ctrl.step++; break;
        case 3: Servo_SetAngle1(90); 	Servo_SetAngle4(90); 	g_move_ctrl.delay_ms = movedelay;	g_move_ctrl.step++; break;
        case 4: if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

/* 设置睡觉姿态后，将下一次步骤检查的间隔设为 500 ms。
 */
// 睡觉动作
static void Process_Sleep(void) {
    if (!Check_Delay()) return;
    switch (g_move_ctrl.step) {
        case 0:
            /* 实机校准：两条前腿朝前，两条后腿朝后。 */
            Servo_SetAngle1(20); /* 右前 */
            Servo_SetAngle2(20); /* 左前 */
            Servo_SetAngle3(160); /* 右后 */
            Servo_SetAngle4(160);  /* 左后 */
            g_move_ctrl.delay_ms = 500;
            g_move_ctrl.step++;
            break;
        case 1: Check_Repeat_And_Continue(); break;
    }
}

/* 四个腿部舵机都传入 20 度，舵机驱动内部负责各通道的方向换算。
 */
// 趴下动作(全朝前）
static void Process_PaXia(void){
	if (!Check_Delay()) return;
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle1(20); Servo_SetAngle2(20); Servo_SetAngle3(20); Servo_SetAngle4(20); g_move_ctrl.delay_ms = 500; g_move_ctrl.step++; break;
        case 1: Check_Repeat_And_Continue(); break;
    }
}

/* 四个腿部舵机共享目标角度，每次调整 2 度，步间设为 10 ms。
 * 达到 30 度或 150 度才进入下一阶段。局部静态角度变量会跨调用保留。
 */
// 摇摆
static void Process_Shake_QianHou(void) {
    if (!Check_Delay()) return;

	static uint8_t Shake_angle = 90;
    switch (g_move_ctrl.step) {
        case 0:if (Shake_angle < 150) {Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;  		break;
        case 1:if (Shake_angle > 30) {Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;			break;
        case 2:if (Shake_angle < 150) {Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;  		break;
        case 3:if (Shake_angle > 30) {Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;			break;
        case 4:if (Shake_angle < 150) {Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;  		break;
        case 5:if (Shake_angle > 30) {Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(Shake_angle);Servo_SetAngle2(Shake_angle);Servo_SetAngle3(Shake_angle);Servo_SetAngle4(Shake_angle);g_move_ctrl.delay_ms = 10;
            } else g_move_ctrl.step++;			break;
        case 6:	if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	
			{Face_Mode=1;Servo_SetAngle1(90);	Servo_SetAngle2(90);	Servo_SetAngle3(90);	Servo_SetAngle4(90);}Check_Repeat_And_Continue();	break;
    }
}

/* 舵机 1 和 2 设为 90 度，舵机 3 和 4 设为 20 度，等待 500 ms 后检查重复次数。
 */
// 蹲下
static void Process_DunXia(void) {
    if (!Check_Delay()) return;
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(20); Servo_SetAngle4(20); g_move_ctrl.delay_ms = 500; g_move_ctrl.step++; break;
        case 1: Check_Repeat_And_Continue(); break;
    }
}

/* 摆动角度和增量与普通摇摆相同，步间设为 5 ms。每轮末尾四腿回到 90 度并等待 500 ms。
 */
// 快速摇摆
static void Process_FAST_Shake_QianHou(void) {
    if (!Check_Delay()) return;

	static uint8_t FAST_Shake_angle = 90;
    switch (g_move_ctrl.step) {
        case 0:if (FAST_Shake_angle < 150) {FAST_Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;  		break;
        case 1:if (FAST_Shake_angle > 30) {FAST_Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;			break;
        case 2:if (FAST_Shake_angle < 150) {FAST_Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;  		break;
        case 3:if (FAST_Shake_angle > 30) {FAST_Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;			break;
        case 4:if (FAST_Shake_angle < 150) {FAST_Shake_angle += 2; // 每次增加2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;  		break;
        case 5:if (FAST_Shake_angle > 30) {FAST_Shake_angle -= 2; // 每次减少2度
                Servo_SetAngle1(FAST_Shake_angle);Servo_SetAngle2(FAST_Shake_angle);Servo_SetAngle3(FAST_Shake_angle);Servo_SetAngle4(FAST_Shake_angle);g_move_ctrl.delay_ms = 5;
            } else g_move_ctrl.step++;			break;
        case 6:	Servo_SetAngle1(90);	Servo_SetAngle2(90);	Servo_SetAngle3(90);	Servo_SetAngle4(90);	g_move_ctrl.delay_ms = 500;g_move_ctrl.step++;	break;
        case 7:	if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))	Face_Mode=1;Check_Repeat_And_Continue();	break;
    }
}

/* 四腿在摆尾期间设为 90 度，尾舵机在 30～150 度间每次调整 1 度，步间设为 2 ms。
 * 每轮结束时设置收尾姿态并把尾舵机输出设为 90 度，局部静态角度仍保留上次的值。
 */
// 摇尾巴
static void Process_Wag_Tail(void) {
    if (!Check_Delay()) return;
	
	static uint8_t Wag_Tail_angle = 90;
    switch (g_move_ctrl.step) {
        case 0: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle > 30) {Wag_Tail_angle--; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 1: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle < 150) {Wag_Tail_angle++; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 2: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle > 30) {Wag_Tail_angle--; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 3: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle < 150) {Wag_Tail_angle++; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 4: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle > 30) {Wag_Tail_angle--; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 5: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(90); Servo_SetAngle4(90); 
				if (Wag_Tail_angle < 150) {Wag_Tail_angle++; 	Servo_SetAngle5(Wag_Tail_angle); g_move_ctrl.delay_ms = 2;}else {g_move_ctrl.step++;} break;
        case 6: Servo_SetAngle1(90); Servo_SetAngle2(90); Servo_SetAngle3(30); Servo_SetAngle4(30); Servo_SetAngle5(90); 
				if (!(g_move_ctrl.completed_repeats + 1 < g_move_ctrl.target_repeats))Face_Mode=1;	Check_Repeat_And_Continue(); break;
    }
}

// ==================== 主处理函数 ====================
/* 空闲时立即返回。有动作时根据 current_state 分派给对应函数。
 * 各动作保存当前 step，下次调用继续检查，不在主循环里用阻塞延时等待舵机。
 */
// 主处理函数 - 在主循环中持续调用,根据当前状态执行相应动作
void Move_Process(void) {
    if (!g_move_ctrl.is_busy) return;
    
    switch (g_move_ctrl.current_state) {
        case MOVE_SLEEP:       	  		Process_Sleep();     			break;
		case MOVE_DunXia:		  		Process_DunXia();	  			break;
        case MOVE_STAND:          		Process_Stand();        		break;
        case MOVE_PaXia:          		Process_PaXia();        		break;
        case MOVE_FORWARD:        		Process_Forward();      		break;
        case MOVE_BEHIND:         		Process_Behind();       		break;
        case MOVE_LEFT:           		Process_Left();         		break;
        case MOVE_RIGHT:          		Process_Right();        		break;
        case MOVE_SHAKE_QIANHOU:  		Process_Shake_QianHou(); 		break;
		case MOVE_FAST_SHAKE_QIANHOU:	Process_FAST_Shake_QianHou();	break;
        case MOVE_WAG_TAIL:       		Process_Wag_Tail();    			break;
        default:                  		Move_Stop();            		break;
    }
}
