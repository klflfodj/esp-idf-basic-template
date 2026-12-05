#pragma once

#include <stdint.h>
#include <stdbool.h>

// ========== TB6612 双路电机驱动 ========== //
//
// 一颗芯片带两路电机，只管方向和占空比，不做闭环。
//
// 用法：
//   tb6612_cfg_t cfg = {
//       .stby_pin = 26,
//       .pwma_pin = 27, .ain1_pin = 14, .ain2_pin = 12,
//       .pwmb_pin = 33, .bin1_pin = 32, .bin2_pin = 15,
//       .pwm_freq = 20000,
//   };
//   tb6612_init(&cfg);
//   tb6612_set(TB6612_CH_A, 500);    // 50% 正转
//   tb6612_brake(TB6612_CH_A);
//
// 必须知道：
//   1. STBY 必须在初始化最后拉高，否则电机不动；
//   2. set(ch, 0) 是滑行，不是刹车；刹车要显式调 tb6612_brake()；
//   3. 换向不要在这里 delay，交给上层先停一个控制周期再反向。

typedef enum
{
    TB6612_CH_A = 0,   // A 通道
    TB6612_CH_B,       // B 通道
} tb6612_ch_t; // TB6612 通道枚举

typedef struct
{
    int      stby_pin;   // 待机脚，高电平工作
    int      pwma_pin;   // A 通道 PWM
    int      ain1_pin;   // A 方向 1
    int      ain2_pin;   // A 方向 2
    int      pwmb_pin;   // B 通道 PWM
    int      bin1_pin;   // B 方向 1
    int      bin2_pin;   // B 方向 2
    uint32_t pwm_freq;   // PWM 频率，建议 20000, 频率越高，电机噪音越小，但占空比分辨率越低
    bool     invert_a;   // A 通道方向取反
    bool     invert_b;   // B 通道方向取反
} tb6612_cfg_t; // TB6612 配置结构体

bool tb6612_init(const tb6612_cfg_t *cfg);              
bool tb6612_set(tb6612_ch_t ch, int16_t output);        
bool tb6612_brake(tb6612_ch_t ch);                      
bool tb6612_coast(tb6612_ch_t ch);                      
bool tb6612_standby(void);                              
bool tb6612_wakeup(void);                               
bool tb6612_deinit(void);                              
