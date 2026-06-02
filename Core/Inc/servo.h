#ifndef __SERVO_H
#define __SERVO_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

void Servo_Init(void);
// 设置目标点 (由 250ms 慢速循环调用)
void Servo_Set_Target(uint8_t is_valid, int16_t x, int16_t y);
// 云台物理平滑驱动器 (由 20ms 极速循环调用)
void Servo_Tick(void);
void Servo_Set_Mode(uint8_t mode);        // 0: 自动模式, 1: 手动遥控模式
void Servo_Manual_Step(int dx, int dy);   // 手动步进控制 (偏移量)

#endif /* __SERVO_H */