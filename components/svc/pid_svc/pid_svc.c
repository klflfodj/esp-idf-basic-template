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

    // 计算微分项
    if (pid->has_prev) // 如果有上一次的测量值
    {
        deriv = (measure - pid->prev_meas) / dt;
    }

    pid->prev_meas = measure; // 更新上一次的测量值
    pid->has_prev  = true;    // 标记有上一次的测量值

    float integral = pid->integral; // 积分项

    // 计算积分项
    if (pid->cfg.ki > 0.0f) // 如果积分系数大于0
    {
        integral += err * dt; // 计算积分项
        integral  = s_clamp(integral, pid -> cfg.integral_max); // 限幅积分项
    }

    float out = pid->cfg.kp * err        // 比例项
              + pid->cfg.ki * integral   // 积分项
              - pid->cfg.kd * deriv;     // 微分项
    
    // 饱和时回退积分，防积分饱和
    if (out > pid->cfg.out_max) // 如果输出大于最大值
    {
        out = pid->cfg.out_max; // 输出最大值
        if (pid->cfg.ki > 0.0f) // 如果积分系数大于0
        {
            integral = (out - pid->cfg.kp * err + pid->cfg.kd * deriv) / pid->cfg.ki; // 回退积分项
        }
    }
    else if (out < -pid->cfg.out_max) // 如果输出小于最小值
    {
        out = -pid->cfg.out_max; // 输出最小值
        if (pid->cfg.ki > 0.0f) // 如果积分系数大于0
        {
            integral = (out - pid->cfg.kp * err + pid->cfg.kd * deriv) / pid->cfg.ki; // 回退积分项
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





