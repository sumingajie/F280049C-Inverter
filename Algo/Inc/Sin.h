/*
 * 三相正弦发生器（Algo 层）：查相位、按拍推进的三路正弦波源。
 *
 * 定位：纯算法，零硬件依赖；不产生真实波形，只按调用节拍算出一个浮点值。
 * 用在哪：App/Src/DCAC.c 把 Sin_Num[] 挂进直流交流句柄，
 *         经 sin_gen / sin_ang 函数指针在控制中断里每拍取一次值。
 *
 * ⚠ 四条最容易踩的约定：
 *   1. SinGen_Init() 一次性装好 Sin_Num[3]：默认三相 50 Hz、相位 0/120/240°、
 *      幅值系数 1、timer_freq = 20 kHz —— 三个相位是写死的，没有参数入口。
 *   2. timer_freq 必须等于**实际调用 SinGen_Generate() 的频率**：
 *      点数 = timer_freq / freq，改定时器节拍而不改这里，输出频率会整体偏移。
 *   3. 单周期点数被夹在 **[50, 65535]** 之间：freq 设得太高只会顶在 50 点，
 *      不会报错，波形会实际变慢。
 *   4. Generate() 会推进 current_idx，属于"有状态"调用；一次控制周期只能调一次。
 *      GetAngle() 只读不改；SetFreq() 会重算点数并清零索引（故意避免相位跳变，
 *      但同时会把三相的相位关系重新对齐，改频时留意）。
 *   5. 所有函数都不判空，传 NULL 直接 HardFault。
 */

#ifndef __SIN_H__
#define __SIN_H__


#include "Algo_Math.h"  /* 数学后端（ST=CMSIS-DSP / TI=标准库）；原来直接 include arm_math.h */
#include <string.h>
#include <stdint.h>     /* 只要 uint32_t 等整型定义。原来 include "main.h" 会把整个 HAL 拖进算法层 */
// 正弦生成器对象
typedef struct
{
    float    freq;          // 正弦波频率，单位 Hz
    float    timer_freq;    // 定时器中断采样频率，单位 Hz
    float    amplitude;      // 幅值系数，基础正弦范围[-1,1]，实际输出 = amplitude * sin(θ)
    float    phase_offset;   // 初始相位偏移，单位：度
    uint32_t total_points;   // 一个周期总采样点数
    uint32_t current_idx;    // 当前采样索引
} SinGen_t;

extern SinGen_t Sin_Num[3];
/**
 * @brief  正弦生成器初始化
 * @return 无。
 */
 void SinGen_Init(float tz_hz);
/**
 * @brief  重新设置频率
 * @note   外部运行时调用；会重新计算采样点数并清零索引，避免相位跳变
 * @param  self  正弦生成器对象指针
 * @param  freq  新频率，单位 Hz
 * @return 无。
 */
void SinGen_SetFreq(SinGen_t *self, float freq);

/**
 * @brief  重新设置幅值
 * @note   外部运行时调用；实际输出 = amplitude * sin(θ)
 * @param  self  正弦生成器对象指针
 * @param  amp   新幅值系数
 * @return 无。
 */
void SinGen_SetAmp(SinGen_t *self, float amp);
/**
 * @brief  获取当前角度（叠加初始相位）
 * @note   输出角度自动归一化至 [0,360) 区间
 * @param  self  正弦生成器对象指针
 * @return 当前总角度，单位：度。
 */
float SinGen_GetAngle(SinGen_t *self);

/**
 * @brief  生成一次正弦输出
 * @note   每次调用索引前进一步；应在定时器中断中周期调用
 * @param  self  正弦生成器对象指针
 * @return 正弦输出值，范围 [-amplitude, amplitude]。
 */
float SinGen_Generate(SinGen_t *self);

#endif
