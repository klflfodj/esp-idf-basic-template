#include "pid_svc.h"

#include <string.h>

#include "esp_log.h"


static const char *TAG = "pid_svc";


// 限幅函数
static float s_clamp(float v, float limit) 
{
    if (v > limit)  return limit;  // 限幅
    if (v < -limit) return -limit;
    return v;
}

// 初始化PID控制器
bool svc_pid_init(svc_pid_t *pid, const svc_pid_cfg_t *cfg)
{
    if (pid == NULL || cfg == NULL || cfg -> out_max <= 0.0f)
    {
        return false;
    }

    memset(pid, 0, sizeof(*pid));// 清零
    pid -> cfg = *cfg;           // 配置

    if (pid -> cfg.integral_max <= 0.0f) 
    {
        pid -> cfg.integral_max = cfg -> out_max; // 积分限幅默认等于输出限幅, 防止积分溢出
    }

    ESP_LOGI(TAG, "init: kp=%.3f ki=%.3f kd=%.3f out=%.0f",
             cfg->kp, cfg->ki, cfg->kd, cfg->out_max); 

    return true;
}

// 计算PID输出
float svc_pid_compute(svc_pid_t *pid, float target, float measure, float dt)
{
    if (pid == NULL || dt <= 0.0f)
    {
        return 0.0f;
    }

    float err = target - measure; // 计算误差
    float deriv = 0.0f;           // 微分项，初始值为0.0f

    // ---------- 积分累加 ----------
    float integral = pid->integral;

    if (pid->cfg.ki > 0.0f) // 积分项
    {
        integral += err * dt;
        integral  = s_clamp(integral, pid->cfg.integral_max); 
    }

    // ---------- 可选前馈 ----------
    float ff = 0.0f;

    if (pid->cfg.use_ff) // 前馈项
    {
        float mag = pid->cfg.ff_offset + fabsf(target) * pid->cfg.ff_gain; // 前馈输出

        if (mag < pid->cfg.ff_min)
        {
            mag = pid->cfg.ff_min;
        }

        ff = (target > 0.0f) ? mag : ((target < 0.0f) ? -mag : 0.0f);
    }

    // ---------- 总和 ----------
    float out = ff                      // 前馈项
              + pid->cfg.kp * err       // 比例项
              + pid->cfg.ki * integral  // 积分项
              - pid->cfg.kd * deriv;    // 微分项

    // ---------- 限幅与抗饱和 ----------
    if (out > pid->cfg.out_max)
    {
        out = pid->cfg.out_max; // 限幅

        if (pid->cfg.ki > 0.0f)
        {
            // 把积分回退到刚好让输出等于限幅值 
            integral = (out - ff - pid->cfg.kp * err + pid->cfg.kd * deriv) / pid->cfg.ki; // 积分回退
            integral = s_clamp(integral, pid->cfg.integral_max); // 积分限幅
        }
    }
    else if (out < -pid->cfg.out_max)
    {
        out = -pid->cfg.out_max; // 限幅

        if (pid->cfg.ki > 0.0f)
        {
            integral = (out - ff - pid->cfg.kp * err + pid->cfg.kd * deriv) / pid->cfg.ki; // 积分回退
            integral = s_clamp(integral, pid->cfg.integral_max);
        }
    }

    pid->integral = integral; // 更新积分项

    return out;
}

// 重置PID控制器
void svc_pid_reset(svc_pid_t *pid)
{
    if (pid == NULL)
    {
        return;
    }

    pid->integral  = 0.0f;   // 重置积分项
    pid->prev_meas = 0.0f;   // 重置上一次的测量值
    pid->has_prev  = false;  // 标记没有上一次的测量值
}





