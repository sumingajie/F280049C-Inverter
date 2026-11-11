#include "Sin.h"


SinGen_t Sin_Num[3]={0};


/**
 * @brief  正弦生成器初始化
 * @note   装填频率、初始相位、幅值；自动计算单周期采样点数并限制范围
 * @param  self        正弦生成器对象指针
 * @param  freq        初始频率，单位 Hz
 * @param  phase_deg   初始相位偏移，单位：度，可正负
 * @param  timer_hz     定时器中断频率，单位 Hz
 * @param  amplitude   初始幅值系数，基础正弦范围[-1,1]，实际输出 = amplitude * sin(θ)
 * @return 无。
 */
static void SinGen_Inits(SinGen_t *self, float freq, float phase_deg, float timer_hz, float amplitude)
{
    self->freq        = freq;
    self->timer_freq  = timer_hz;
    self->amplitude   = amplitude;
    self->phase_offset = phase_deg;

    self->total_points = (uint32_t)(timer_hz / freq);
    if (self->total_points < 50)
        self->total_points = 50;
    else if (self->total_points > 65535)
        self->total_points = 65535;

    self->current_idx = 0;
}

/**
 * @brief  正弦生成器初始化
 * @return 无。
 */
void SinGen_Init(float tz_hz)
{
  SinGen_Inits(&Sin_Num[0],50,0,tz_hz,1);
//   SinGen_Inits(&Sin_Num[1],50,120,20e3,1);
//   SinGen_Inits(&Sin_Num[2],50,240,20e3,1);
}

/**
 * @brief  重新设置频率
 * @note   外部运行时调用；会重新计算采样点数并清零索引，避免相位跳变
 * @param  self  正弦生成器对象指针
 * @param  freq  新频率，单位 Hz
 * @return 无。
 */
void SinGen_SetFreq(SinGen_t *self, float freq)
{
    self->freq = freq;
    self->total_points = (uint32_t)(self->timer_freq / freq);

    if (self->total_points < 50)
        self->total_points = 50;
    else if (self->total_points > 65535)
        self->total_points = 65535;

    self->current_idx = 0;
}

/**
 * @brief  重新设置幅值
 * @note   外部运行时调用；实际输出 = amplitude * sin(θ)
 * @param  self  正弦生成器对象指针
 * @param  amp   新幅值系数
 * @return 无。
 */
void SinGen_SetAmp(SinGen_t *self, float amp)
{
    self->amplitude = amp;
}

/**
 * @brief  获取当前角度（叠加初始相位）
 * @note   输出角度自动归一化至 [0,360) 区间
 * @param  self  正弦生成器对象指针
 * @return 当前总角度，单位：度。
 */
float SinGen_GetAngle(SinGen_t *self)
{
    float angle = (360.0f * self->current_idx) / self->total_points + self->phase_offset;

    while (angle >= 360.0f)
        angle -= 360.0f;
    while (angle < 0.0f)
        angle += 360.0f;

    return angle;
}

/**
 * @brief  生成一次正弦输出
 * @note   每次调用索引前进一步；应在定时器中断中周期调用
 * @param  self  正弦生成器对象指针
 * @return 正弦输出值，范围 [-amplitude, amplitude]。
 */
float SinGen_Generate(SinGen_t *self)
{
    float angle_deg = SinGen_GetAngle(self);
    float angle_rad = angle_deg * (3.1415926f / 180.0f);

    float out = self->amplitude * Algo_Sin_f32(angle_rad);   /* 平台无关（见 Algo_Math.h） */

    self->current_idx++;
    if (self->current_idx >= self->total_points)
        self->current_idx = 0;

    return out;
}
