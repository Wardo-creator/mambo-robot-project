#pragma once
#include "Move.h"

typedef enum {
    CONTROL_NONE, CONTROL_VOICE, CONTROL_NRF24, CONTROL_BLUETOOTH
} ControlSource;
typedef enum {
    ROBOT_IDLE, ROBOT_SEARCH, ROBOT_MOVING, ROBOT_ACTION,
    ROBOT_STOPPING, ROBOT_STOPPED, ROBOT_FAULT
} RobotState;
extern volatile ControlSource CurrentControlSource;
extern volatile RobotState Robot_State;
extern volatile uint32_t Robot_Dropped;

uint8_t Robot_Valid(uint8_t cmd);
void Robot_Command(uint8_t cmd, ControlSource source, uint32_t at);
void Robot_Fault(void);
void Robot_Process(void);
