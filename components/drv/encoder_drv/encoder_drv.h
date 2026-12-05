#pragma once

#include <stdint.h>
#include <stdbool.h>

// ========== 编码器驱动（多实例）========== //
//
// 只负责数脉冲：PCNT 读 16 位，update() 里处理回绕并累加成 64 位。
// 速度、RPM、距离换算都在 svc，drv 不掺和。
//
// 用法：
//   drv_encoder_cfg_t cfg = { .unit = 0, .pin_a = 18, .pin_b = 19 };
//   drv_encoder_t *enc = drv_encoder_init(&cfg);
//
//   // 10ms 周期任务里
//   drv_encoder_update(enc);
//   int32_t delta;
//   drv_encoder_get_delta(enc, &delta);

#define DRV_ENCODER_MAX   4 // 最多几路编码器

typedef struct drv_encoder drv_encoder_t; // 编码器句柄

typedef struct
{
    int      unit;        // PCNT 单元
    int      pin_a;       // A 相
    int      pin_b;       // B 相
    uint32_t glitch_ns;   // 毛刺滤波，0 = 关闭
    bool     pullup;      // 内部上拉
    bool     invert;      // 计数方向取反
} drv_encoder_cfg_t; // 编码器配置结构体

drv_encoder_t *drv_encoder_init(const drv_encoder_cfg_t *cfg); 
bool drv_encoder_update(drv_encoder_t *enc);                   
bool drv_encoder_get_count(const drv_encoder_t *enc, int64_t *out_count); 
bool drv_encoder_get_delta(const drv_encoder_t *enc, int32_t *out_delta); 
bool drv_encoder_reset(drv_encoder_t *enc);                    
bool drv_encoder_deinit(drv_encoder_t *enc);                    

