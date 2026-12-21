#include <assert.h>
#include "RobotControl.h"
#include "Servo.h"

static uint32_t now = UINT32_MAX - 200;
uint32_t HAL_GetTick(void) { return now; }
float Servo_Target[5] = {90,90,90,90,90};
#define MOCK(n) void Servo_SetAngle##n(float a) { Servo_Target[n-1] = a; }
MOCK(1) MOCK(2) MOCK(3) MOCK(4) MOCK(5)

static void tick(unsigned ms)
{
    while (ms--) { ++now; Robot_Process(); }
}
static void send(uint8_t cmd)
{
    Robot_Command(cmd, CONTROL_BLUETOOTH, now);
    Robot_Process();
}
int main(void)
{
    Move_Init();
    send(7);
    tick(20);
    assert(Robot_State == ROBOT_SEARCH && Servo_Target[0] == 81);
    tick(80);
    send(7);
    assert(Servo_Target[0] == 45);
    tick(499);
    assert(Robot_State == ROBOT_SEARCH);
    tick(1);
    assert(Robot_State == ROBOT_STOPPING);
    tick(220);
    assert(Robot_State == ROBOT_FAULT);
    send(8);
    assert(Robot_State == ROBOT_FAULT);
    send(0);
    tick(30);
    send(8);
    tick(80);
    assert(Servo_Target[1] < 90);
    send(7);
    assert(Robot_State == ROBOT_STOPPING);
    tick(120);
    assert(g_move_ctrl.current_state == MOVE_LEFT);
    send(0);
    tick(300);
    assert(Robot_State == ROBOT_STOPPED);
    for (int i=0;i<5;i++) assert(Servo_Target[i] == 90);
    send(1);
    send(2);
    send(4);
    tick(510);
    assert(g_move_ctrl.current_state == MOVE_DunXia);
    send(0);
    tick(1500);
    assert(Robot_State == ROBOT_STOPPED);
    Robot_Command(7, CONTROL_VOICE, now);
    tick(4000);
    assert(Robot_State == ROBOT_IDLE);
    return 0;
}
