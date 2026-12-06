#pragma once

#include <stdbool.h>

// ========== PID + 可选线性前馈 ========== //
//
// 纯算法：不碰硬件、不建任务、不存目标值。
// 微分作用在实测值上，积分带限幅和抗饱和。
//
// 前馈可选：use_ff = false 就是纯 PID；true 时按目标值直接给一个基础输出，
// 适合“目标→执行器”近似线性的对象（电机转速、加热功率等）。
//
// 用法：
//   svc_pid_t pid;
//   svc_pid_cfg_t cfg = {
//       .kp = 2.0f, .ki = 1.0f, .kd = 0.0f,
//       .out_max = 1000.0f, .integral_max = 400.0f,
//
//       .use_ff    = true,
//       .ff_gain   = 4.53f,   // 输出/rpm
//       .ff_offset = 38.0f,   // 死区偏置
//       .ff_min    = 110.0f,  // 启动补偿，0 = 不启用
//   };
//   svc_pid_init(&pid, &cfg);
//
//   // 10ms 周期
//   float out = svc_pid_compute(&pid, target_rpm, measure_rpm, 0.01f);
//
//   // 目标方向变了、或停车，清一下
//   svc_pid_reset(&pid);
//
// 必须知道的：
//   1. 输出已经限幅在 ±out_max，调用方不用再限；
//   2. ki = 0 时不做积分，也不会除零；
//   3. 前馈只跟目标有关，不跟误差有关，所以不会引起振荡；
//   4. 前馈偏了由 PID 补，模型变了（比如电池电压掉）只改 cfg；
//   5. kd 对编码器量化噪声敏感，速度环一般先给 0；
//   6. target = 0 时前馈输出 0，但积分可能还有残留，停车前建议 reset。

typedef struct
{
    float kp;           // 比例
    float ki;           // 积分
    float kd;           // 微分
    float out_max;      // 输出限幅（对称）
    float integral_max; // 积分限幅

    bool  use_ff;      // 是否启用前馈
    float ff_gain;     // 输出/目标单位，比如 4.53
    float ff_offset;   // 死区偏置，比如 38
    float ff_min;      // 启动补偿，比如 110；0 = 不启用
} svc_pid_cfg_t; // PID 配置

typedef struct
{
    svc_pid_cfg_t cfg;        // PID 配置
    float         integral;   // 积分累计值
    float         prev_meas;  // 上次测量值
    bool          has_prev;   // 是否有上次测量值
} svc_pid_t; // PID 状态

bool  svc_pid_init(svc_pid_t *pid, const svc_pid_cfg_t *cfg);
float svc_pid_compute(svc_pid_t *pid, float target, float measure, float dt);
void  svc_pid_reset(svc_pid_t *pid);
