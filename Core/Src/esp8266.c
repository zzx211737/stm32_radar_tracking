#include "esp8266.h"
#include <stdio.h>
#include <string.h>
#include "servo.h"

// 定义接收缓冲区
uint8_t esp_rx_byte;
char esp_rx_buf[256];
uint16_t esp_rx_idx = 0;

// 引入 CubeMX 生成的 USART1 句柄
extern UART_HandleTypeDef huart1;

/**
 * @brief  ESP8266 初始化：每次开机强制启动 TCP 服务器
 */
void ESP8266_Init(void) {
    // 1. ESP8266 上电启动比较慢，给它 2 秒钟的开机时间
    HAL_Delay(2000); 

    // 2. 准备指令
    char *cmd_mux = "AT+CIPMUX=1\r\n";
    char *cmd_server = "AT+CIPSERVER=1,8080\r\n";

    // 3. 发送开启多连接指令
    HAL_UART_Transmit(&huart1, (uint8_t *)cmd_mux, strlen(cmd_mux), 1000);
    HAL_Delay(500); // 必须等它回复 OK，给它 500ms 反应时间

    // 4. 发送开启 TCP 服务器指令
    HAL_UART_Transmit(&huart1, (uint8_t *)cmd_server, strlen(cmd_server), 1000);
    HAL_Delay(500); 
    
    // 此时服务器已经建立，等待手机连接！
}

// 开启 ESP8266 的接收中断 (需要在 main.c 中调用一次)
void ESP8266_Start_Rx(void) {
    HAL_UART_Receive_IT(&huart1, &esp_rx_byte, 1);
}

// 重写 HAL 库的串口接收完成回调函数
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    // 处理 ESP8266 (USART1) 的数据
    if (huart->Instance == USART1) {
        esp_rx_buf[esp_rx_idx++] = esp_rx_byte;
        
        // 手机端的 TCP 调试助手通常会带换行符 \n，以此作为指令结束标志
        if (esp_rx_byte == '\n' || esp_rx_idx >= 255) {
            esp_rx_buf[esp_rx_idx] = '\0'; // 添加字符串结束符
            
            // ? 暴力字符串解析指令
            if (strstr(esp_rx_buf, "AUTO")) {
                Servo_Set_Mode(0); // 切回自动模式
            } 
            else if (strstr(esp_rx_buf, "MAN")) {
                Servo_Set_Mode(1); // 切换到手动模式
            } 
            // 手动模式下的十字方向键 (每次移动 50 个 PWM 的幅度，如果觉得慢可以改大)
            else if (strstr(esp_rx_buf, "UP")) {
                Servo_Manual_Step(0, -50); // 注意 Y 轴极性，减小是抬头
            } 
            else if (strstr(esp_rx_buf, "DOWN")) {
                Servo_Manual_Step(0, 50);  // Y 轴加大是低头
            } 
            else if (strstr(esp_rx_buf, "LEFT")) {
                Servo_Manual_Step(50, 0);  // 注意 X 轴极性，可根据实际反转正负
            } 
            else if (strstr(esp_rx_buf, "RIGHT")) {
                Servo_Manual_Step(-50, 0); 
            }
            
            // 清空缓冲区，准备接下一条指令
            esp_rx_idx = 0;
            memset(esp_rx_buf, 0, sizeof(esp_rx_buf));
        }
        
        // 重新开启下一次接收中断
        HAL_UART_Receive_IT(&huart1, &esp_rx_byte, 1);
    }
}

/**
 * @brief  在 AP 服务器模式下，打包并发送数据
 */
void ESP8266_Send_Telemetry(float temp, int16_t x, int16_t y, uint8_t is_alarm) {
    char json_buffer[128];
    char cmd_buffer[32];
    
    // 1. 先把业务数据打包成 JSON 字符串
    sprintf(json_buffer, "{\"temp\":%.1f,\"x\":%d,\"y\":%d,\"alarm\":%d}\r\n", 
            temp, x, y, is_alarm);
            
    // 2. 计算这串 JSON 一共有多少个字节
    uint16_t json_len = strlen(json_buffer);
    
    // 3. 组装 CIPSEND 指令。
    // 注意：作为服务器，默认第一个连进来的设备(比如你的手机) ID是 0
    sprintf(cmd_buffer, "AT+CIPSEND=0,%d\r\n", json_len);
    
    // 4. 第一步发送：告诉 ESP8266 我们要发多少数据
    HAL_UART_Transmit(&huart1, (uint8_t *)cmd_buffer, strlen(cmd_buffer), 50);
    
    // 5. 必须稍微等一下，让 ESP8266 内部处理并返回 ">" 符号
    HAL_Delay(10); 
    
    // 6. 第二步发送：正式把 JSON 数据砸过去
    HAL_UART_Transmit(&huart1, (uint8_t *)json_buffer, json_len, 50);
}