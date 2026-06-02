#ifndef __LD2452_H
#define __LD2452_H

#include "stm32f4xx_hal.h"
#include <stdbool.h>

/* 雷达目标结构体 */
typedef struct {
    int16_t x;       // X坐标 (mm)
    int16_t y;       // Y坐标 (mm)
    int16_t speed;   // 速度 (cm/s)
    uint16_t res;    // 距离分辨率
    bool is_valid;   // 目标是否有效(不在区域内时数据为0)
} LD2452_Target_t;

/* 雷达数据包结构体 (最大支持3个目标) */
typedef struct {
    LD2452_Target_t target[3];
    bool is_updated; // 新数据刷新标志
} LD2452_Data_t;

/* 全局雷达数据对外接口 */
extern LD2452_Data_t RadarData;

/* 函数声明 */
void LD2452_Init(void);
void LD2452_UART_RxCpltCallback(UART_HandleTypeDef *huart);

void LD2452_Poll(void); // 新增这句

#endif /* __LD2452_H */