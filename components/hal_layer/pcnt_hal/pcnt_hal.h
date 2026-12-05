#pragma once

#include <stdint.h>
#include <stdbool.h>

// ========== PCNT（硬件脉冲计数器）========== //
//
// 只做一件事：把 A/B 两相编码器接到 PCNT 上，硬件四倍频计数。
//
// 用法：
//   hal_pcnt_cfg_t cfg = {
//       .unit       = 0,
//       .pin_a      = 4,
//       .pin_b      = 5,
//       .glitch_ns  = 1000,
//       .pullup     = false,
//   };
//   hal_pcnt_init(&cfg);
//
//   int16_t count;
//   hal_pcnt_get_count(0, &count);   // 16 位，±32767
//
// 必须知道：
//   1. 计数是 16 位的，高速下约 3 秒溢出，调用方要周期性读并累加；
//   2. unit 0~7，每个 unit 独占一路编码器；
//   3. 计数方向由 A/B 相位决定，装反了用 cfg.invert 改，不要改接线。

typedef struct
{
    int      unit;        // PCNT 单元 0~7
    int      pin_a;       // A 相
    int      pin_b;       // B 相
    uint32_t glitch_ns;   // 毛刺滤波，0 = 关闭
    bool     pullup;      // 内部上拉（编码器开漏且供电 3.3V 时才用）
    bool     invert;      // 计数方向取反
} hal_pcnt_cfg_t; // PCNT 配置结构体

bool hal_pcnt_init(const hal_pcnt_cfg_t *cfg);
bool hal_pcnt_get_count(int unit, int32_t *out_count);
bool hal_pcnt_reset(int unit);
bool hal_pcnt_deinit(int unit);
