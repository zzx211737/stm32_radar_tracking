#include "ld2452.h"

extern UART_HandleTypeDef huart6;

LD2452_Data_t RadarData = {0};

// 探针变量
volatile uint32_t debug_rx_cnt = 0;    
volatile uint32_t debug_frame_cnt = 0; 

#define RX_BUF_SIZE 256
uint8_t rx_buffer[RX_BUF_SIZE];
uint16_t read_idx = 0;

typedef enum {
    STATE_HEAD1 = 0,
    STATE_HEAD2,
    STATE_HEAD3,
    STATE_HEAD4,
    STATE_PAYLOAD,
    STATE_TAIL1,
    STATE_TAIL2
} LD2452_State_t;

static LD2452_State_t rx_state = STATE_HEAD1;
static uint8_t payload_buffer[24]; 
static uint8_t payload_idx = 0;

void LD2452_Init(void) {
    HAL_UART_Receive_DMA(&huart6, rx_buffer, RX_BUF_SIZE);
}

/**
 * @brief  严格按照 HLK-LD2452 手册解析数据 (符号-绝对值 格式)
 * @param  low:  低字节
 * @param  high: 高字节
 * @retval 解析后的真实带符号十进制数值
 */
static int16_t LD2452_Parse_Manual_Algorithm(uint8_t low, uint8_t high) {
    // 1. 组合成 16 位无符号数 (例如 X 坐标的 0x030E = 782)
    uint16_t raw_val = (high << 8) | low;
    
    // 2. 提取最高位 (Bit 15) 作为符号判断
    // 0x8000 是二进制的 1000 0000 0000 0000
    uint8_t is_positive = (raw_val & 0x8000) ? 1 : 0;
    
    // 3. 提取其余 15 位作为绝对值
    // 0x7FFF 是二进制的 0111 1111 1111 1111
    int16_t absolute_val = raw_val & 0x7FFF;
    
    // 4. 根据符号位返回最终结果
    // 手册规定：最高位 1 对应正数，0 对应负数
    if (is_positive) {
        return absolute_val;          // 正数直接返回绝对值
    } else {
        return -absolute_val;         // 负数取反返回 (如果是 0，-0 还是 0)
    }
}

static void LD2452_Process_Frame(void) {
    debug_frame_cnt++; 
    
    // 我们只关心目标 1 的数据！(数组前 8 个字节)
    uint8_t *p = &payload_buffer[0];
    
    // 提取目标 1 的 X, Y 坐标和速度 (严格使用手册算法)
    RadarData.target[0].x     = LD2452_Parse_Manual_Algorithm(p[0], p[1]);
    RadarData.target[0].y     = LD2452_Parse_Manual_Algorithm(p[2], p[3]);
    RadarData.target[0].speed = LD2452_Parse_Manual_Algorithm(p[4], p[5]);
    
    // 提取距离分辨率 (这个是普通的 16 位无符号数，不用符号判断)
    RadarData.target[0].res   = (p[7] << 8) | p[6];
    
    // 判断目标 1 是否有效 (如果 X 和 Y 都是 0，通常认为没目标)
    if (RadarData.target[0].x == 0 && RadarData.target[0].y == 0) {
        RadarData.target[0].is_valid = false;
    } else {
        RadarData.target[0].is_valid = true;
    }
    
    // 为了代码安全，把目标 2 和 3 强行置为无效，防止后面误用
    RadarData.target[1].is_valid = false;
    RadarData.target[2].is_valid = false;
    
    RadarData.is_updated = true; 
}

static void LD2452_ParseByte(uint8_t rx_byte) {
    debug_rx_cnt++; 
    
    switch (rx_state) {
        case STATE_HEAD1:
            if (rx_byte == 0xAA) rx_state = STATE_HEAD2;
            break;
        case STATE_HEAD2:
            if (rx_byte == 0xFF) rx_state = STATE_HEAD3;
            else if (rx_byte == 0xAA) rx_state = STATE_HEAD2;
            else rx_state = STATE_HEAD1;
            break;
        case STATE_HEAD3:
            if (rx_byte == 0x03) rx_state = STATE_HEAD4;
            else if (rx_byte == 0xAA) rx_state = STATE_HEAD2;
            else rx_state = STATE_HEAD1;
            break;
        case STATE_HEAD4:
            if (rx_byte == 0x00) {
                rx_state = STATE_PAYLOAD;
                payload_idx = 0;
            }
            else if (rx_byte == 0xAA) rx_state = STATE_HEAD2;
            else rx_state = STATE_HEAD1;
            break;
        case STATE_PAYLOAD:
            payload_buffer[payload_idx++] = rx_byte;
            if (payload_idx >= 24) rx_state = STATE_TAIL1;
            break;
        case STATE_TAIL1:
            rx_state = (rx_byte == 0x55) ? STATE_TAIL2 : STATE_HEAD1;
            break;
        case STATE_TAIL2:
            if (rx_byte == 0xCC) {
                LD2452_Process_Frame(); 
            }
            rx_state = STATE_HEAD1;
            break;
        default:
            rx_state = STATE_HEAD1;
            break;
    }
}

void LD2452_Poll(void) {
    uint16_t write_idx = (RX_BUF_SIZE - __HAL_DMA_GET_COUNTER(huart6.hdmarx)) % RX_BUF_SIZE;
    
    while (read_idx != write_idx) {
        LD2452_ParseByte(rx_buffer[read_idx]);
        read_idx = (read_idx + 1) % RX_BUF_SIZE;
    }
}

// 串口错误急救机制
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART6) {
        __HAL_UART_CLEAR_OREFLAG(huart);
        __HAL_UART_CLEAR_FEFLAG(huart);
        __HAL_UART_CLEAR_NEFLAG(huart);
        HAL_UART_AbortReceive(huart);
        HAL_UART_Receive_DMA(&huart6, rx_buffer, RX_BUF_SIZE);
    }
}