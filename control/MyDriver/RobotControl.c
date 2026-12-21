#include "RobotControl.h"

volatile ControlSource CurrentControlSource;
volatile RobotState Robot_State;
volatile uint32_t Robot_Dropped;

typedef struct {
    uint8_t cmd;
    ControlSource source;
} Action;
static Action queue[8];
static unsigned head, count;
static uint8_t active, fault, centered;
static uint32_t lastRx, lastStep;

uint8_t Robot_Valid(uint8_t cmd)
{
    return cmd <= 9 || (cmd >= 0x10 && cmd <= 0x12);
}

static uint8_t Motion(uint8_t cmd)
{
    return cmd >= 5 && cmd <= 8;
}

static void Start(Action a)
{
    uint8_t cmd = a.cmd;
    uint8_t remote = a.source != CONTROL_VOICE;
    CurrentControlSource = a.source;
    active = cmd;
    Robot_State = !Motion(cmd) ? ROBOT_ACTION :
                  cmd >= 7 ? ROBOT_SEARCH : ROBOT_MOVING;
    switch (cmd) {
        case 0x01: Face_Mode=0; Move_Start_Continuous(MOVE_SLEEP, 1); break;
        case 0x02: Face_Mode=1; Move_Start_Continuous(MOVE_DunXia, 1); break;
        case 0x04: Face_Mode=1; Move_Start_Continuous(MOVE_PaXia, 1); break;
        case 0x05: Face_Mode=2; Move_Start_Continuous(MOVE_FORWARD, remote ? 0 : 2); break;
        case 0x06: Face_Mode=2; Move_Start_Continuous(MOVE_BEHIND, remote ? 0 : 2); break;
        case 0x07: Face_Mode=2; Move_Start_Continuous(MOVE_LEFT, remote ? 0 : 5); break;
        case 0x08: Face_Mode=2; Move_Start_Continuous(MOVE_RIGHT, remote ? 0 : 5); break;
        case 0x09: Face_Mode=2; Move_Start_Continuous(MOVE_SHAKE_QIANHOU, 1); break;
        case 0x10: Face_Mode=4; Move_Start_Continuous(MOVE_FAST_SHAKE_QIANHOU, 1); break;
        case 0x11: Face_Mode=4; Move_Start_Continuous(MOVE_FAST_SHAKE_QIANHOU, 1); break;
        case 0x12: Face_Mode=2; Move_Start_Continuous(MOVE_WAG_TAIL, 1); break;
    }
}

static void Center(void)
{
    if (Robot_State == ROBOT_STOPPING) return;
    Move_Stop();
    active = centered = 0;
    lastStep = HAL_GetTick() - 20U;
    Robot_State = ROBOT_STOPPING;
    Face_Mode = 1;
}

void Robot_Fault(void)
{
    fault = 1;
    count = 0;
    CurrentControlSource = CONTROL_NONE;
    if (Robot_State != ROBOT_FAULT) Center();
}

static uint8_t Expired(uint32_t now)
{
    return ((Motion(active) && CurrentControlSource != CONTROL_VOICE) ||
         (count && Motion(queue[head].cmd) && queue[head].source != CONTROL_VOICE))
        && now - lastRx >= 500U;
}

void Robot_Command(uint8_t cmd, ControlSource source, uint32_t at)
{
    Action a = {cmd, source};
    if (!Robot_Valid(cmd)) return;
    if (!cmd || cmd == 3) {
        count = fault = 0;
        CurrentControlSource = source;
        if (Robot_State != ROBOT_STOPPED) Center();
        return;
    }
    if (fault || (Robot_State == ROBOT_STOPPING && !count)) return;

    if (Expired(at)) {
        Robot_Fault();
        return;
    }
    if (Motion(cmd)) {
        lastRx = at;
        count = 0;
        if (active == cmd && CurrentControlSource == source && Move_IsBusy()) return;
        Center();
    } else if (Motion(active) || (count && Motion(queue[head].cmd))) {
        count = 0;
        Center();
    } else if (active == cmd && !count && Move_IsBusy()) return;

    if (count == 8) {
        ++Robot_Dropped;
        return;
    }
    queue[(head + count++) % 8] = a;
}

void Robot_Process(void)
{
    uint32_t now = HAL_GetTick();
    /* 换向期间也要检查待执行的运动指令。 */
    if (Expired(now))
        Robot_Fault();

    if (Robot_State == ROBOT_STOPPING) {
        if (now - lastStep < 20U) return;
        lastStep = now;
        if (!centered) {
            centered = Move_CenterStep();
            return;
        }
        Robot_State = fault ? ROBOT_FAULT : ROBOT_STOPPED;
    }
    if (fault) return;
    if (!Move_IsBusy()) {
        active = 0;
        if (count) {
            Start(queue[head]);
            head = (head + 1) % 8;
            --count;
        } else if (Robot_State != ROBOT_STOPPED) {
            Robot_State = ROBOT_IDLE;
            CurrentControlSource = CONTROL_NONE;
        }
    }
    Move_Process();
}
