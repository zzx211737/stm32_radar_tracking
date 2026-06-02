#include "servo.h"
#include <stdlib.h> 
#include <math.h>
extern TIM_HandleTypeDef htim4;

#define SERVO_CENTER_PWM  1500 
#define SERVO_MIN_PWM     500  
#define SERVO_MAX_PWM     2500 

#define SERVO_PWM_PER_DEGREE  11.1f  

#define PI 3.14159265f

static uint8_t system_mode = 0; // 0: Auto, 1: Manual
static int manual_pwm_x = SERVO_CENTER_PWM;
static int manual_pwm_y = SERVO_CENTER_PWM;

// 极性已修正的查表法
typedef struct {
    int16_t distance_mm;
    int target_pwm;
} DistanceMap_t;

DistanceMap_t Y_Axis_Map[] = {
    {400,  1300},  // 极近：强制抬头
    {800,  1400},
		{1000, 1500},
    {1200, 1600},  
    {2000, 1700},  // 2米：平视
    {4000, 1800}   // 极远：微低头
};
#define MAP_SIZE (sizeof(Y_Axis_Map) / sizeof(Y_Axis_Map[0]))

static int current_pwm_x = SERVO_CENTER_PWM;
static int current_pwm_y = SERVO_CENTER_PWM;
static int target_pwm_x  = SERVO_CENTER_PWM;
static int target_pwm_y  = SERVO_CENTER_PWM;

static uint32_t target_lost_time = 0;
static uint8_t  is_tracking = 0;

// ? 新增：雷达原始数据柔性滤波器 (替代死区)
static float filtered_x = 0.0f;
static float filtered_y = 2000.0f;

void Servo_Init(void) {
    HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_3); 
    HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_4); 
}

static int Get_Mapped_PWM_Y(int16_t y_dist) {
    if (y_dist <= Y_Axis_Map[0].distance_mm) return Y_Axis_Map[0].target_pwm;
    if (y_dist >= Y_Axis_Map[MAP_SIZE-1].distance_mm) return Y_Axis_Map[MAP_SIZE-1].target_pwm;

    for (int i = 0; i < MAP_SIZE - 1; i++) {
        if (y_dist >= Y_Axis_Map[i].distance_mm && y_dist <= Y_Axis_Map[i+1].distance_mm) {
            float ratio = (float)(y_dist - Y_Axis_Map[i].distance_mm) / (Y_Axis_Map[i+1].distance_mm - Y_Axis_Map[i].distance_mm);
            int diff_pwm = Y_Axis_Map[i+1].target_pwm - Y_Axis_Map[i].target_pwm;
            return Y_Axis_Map[i].target_pwm + (int)(ratio * diff_pwm);
        }
    }
    return SERVO_CENTER_PWM;
}

void Servo_Set_Mode(uint8_t mode) {
    system_mode = mode;
    if (mode == 1) {
        // ? 切换到手动模式的瞬间，把当前云台的位置继承过来，防止突然回中抽搐
        manual_pwm_x = current_pwm_x;
        manual_pwm_y = current_pwm_y;
    }
}

void Servo_Manual_Step(int dx, int dy) {
    if (system_mode == 1) {
        manual_pwm_x += dx;
        manual_pwm_y += dy;
        
        // 手动模式也必须有软限幅保护！
        if (manual_pwm_x < SERVO_MIN_PWM) manual_pwm_x = SERVO_MIN_PWM;
        if (manual_pwm_x > SERVO_MAX_PWM) manual_pwm_x = SERVO_MAX_PWM;
        if (manual_pwm_y < SERVO_MIN_PWM) manual_pwm_y = SERVO_MIN_PWM;
        if (manual_pwm_y > SERVO_MAX_PWM) manual_pwm_y = SERVO_MAX_PWM;
    }
}

void Servo_Set_Target(uint8_t is_valid, int16_t x, int16_t y) {
    if (is_valid) {
        if (!is_tracking) {
            // 刚抓到目标的瞬间，数据立刻对齐
            filtered_x = x;
            filtered_y = y;
        }
        is_tracking = 1;
        target_lost_time = HAL_GetTick();

        // 工业级数据滤波：消除雷达检测的轻微噪声
        filtered_x = filtered_x * 0.5f + (float)x * 0.5f;
        filtered_y = filtered_y * 0.8f + (float)y * 0.2f;

        // ==========================================
        // ? 终极 X 轴计算：三角函数绝对角度映射
        // ==========================================
        // 1. 使用 atan2f 算出目标相对于正前方的真实夹角 (弧度)
        float angle_rad = atan2f(filtered_x, filtered_y);
        
        // 2. 将弧度转换为角度
        float angle_deg = angle_rad * (180.0f / PI);
        
        // 3. 转换为舵机 PWM
        target_pwm_x = SERVO_CENTER_PWM - (int)(angle_deg * SERVO_PWM_PER_DEGREE);

        // ==========================================
        // ? 终极 Y 轴计算：直接使用滤波后的深度查表
        // (完美修复了之前的变量报错问题)
        // ==========================================
        target_pwm_y = Get_Mapped_PWM_Y((int16_t)filtered_y);

    } else {
        if (is_tracking) {
            if (HAL_GetTick() - target_lost_time > 2000) {
                is_tracking = 0;
                target_pwm_x = SERVO_CENTER_PWM;
                target_pwm_y = SERVO_CENTER_PWM;
            }
        } else {
            target_pwm_x = SERVO_CENTER_PWM;
            target_pwm_y = SERVO_CENTER_PWM;
        }
    }

    // 软限幅保护
    if (target_pwm_x < SERVO_MIN_PWM) target_pwm_x = SERVO_MIN_PWM;
    if (target_pwm_x > SERVO_MAX_PWM) target_pwm_x = SERVO_MAX_PWM;
    if (target_pwm_y < SERVO_MIN_PWM) target_pwm_y = SERVO_MIN_PWM;
    if (target_pwm_y > SERVO_MAX_PWM) target_pwm_y = SERVO_MAX_PWM;
}

void Servo_Tick(void) {
    // ? 终极仲裁：当前到底该听谁的？
    int final_target_x = (system_mode == 0) ? target_pwm_x : manual_pwm_x;
    int final_target_y = (system_mode == 0) ? target_pwm_y : manual_pwm_y;

    // 下面的平滑算法保持不变，只是把 target_pwm 换成了 final_target
    if (abs(final_target_x - current_pwm_x) < 3) {
        current_pwm_x = final_target_x;
    } else {
        current_pwm_x = (int)(current_pwm_x * 0.85f + final_target_x * 0.15f); 
    }

    if (abs(final_target_y - current_pwm_y) < 3) {
        current_pwm_y = final_target_y;
    } else {
        current_pwm_y = (int)(current_pwm_y * 0.90f + final_target_y * 0.10f); 
    }

    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_3, current_pwm_x);
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_4, current_pwm_y);
}