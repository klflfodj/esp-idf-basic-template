#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "encoder_drv.h"
#include "tb6612_drv.h"

// ========== 电机服务（编码器 + TB6612 通道）========== //
//
// 只做组合与测量，不做闭环、不做滤波：
//   - 开环输出 -1000~1000
//   - 读编码器，给原始 RPM
//   - 提供位置（累计计数）
//
// PID、超时保护、低通滤波都在 app 或更高层，不属于这里。
//
// 用法：
//   svc_motor_cfg_t cfg = { .enc = enc, .ch = TB6612_CH_A, .cpr = 1560.0f };
//   svc_motor_t *m = svc_motor_init(&cfg);
//
//   // 10ms 周期
//   svc_motor_update(m);
//   svc_motor_set_output(m, 500);
//   float rpm;
//   svc_motor_get_rpm(m, &rpm);

#define SVC_MOTOR_MAX   4 // 电机最大数量

typedef struct svc_motor svc_motor_t; // 电机句柄，内部结构不暴露

typedef struct
{
    drv_encoder_t *enc;   // 编码器句柄，外面创建
    tb6612_ch_t    ch;    // TB6612 通道
    float          cpr;   // 输出轴一圈计数，1560
} svc_motor_cfg_t; // 电机服务配置

svc_motor_t *svc_motor_init(const svc_motor_cfg_t *cfg); 
bool svc_motor_update(svc_motor_t *m);                   
bool svc_motor_set_output(svc_motor_t *m, int16_t out);  
bool svc_motor_brake(svc_motor_t *m);                   
bool svc_motor_coast(svc_motor_t *m);                 
bool svc_motor_stop(svc_motor_t *m);                   
bool svc_motor_get_rpm(const svc_motor_t *m, float *out_rpm); 
bool svc_motor_get_counts(const svc_motor_t *m, int64_t *out_counts); 
bool svc_motor_reset(svc_motor_t *m);                   
bool svc_motor_deinit(svc_motor_t *m);                  


