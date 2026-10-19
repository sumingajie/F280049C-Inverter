/*
 * Algo 层的通用数学小工具（纯 C、零硬件依赖、可在 PC 上编译）。
 *
 * 历史与现状：
 *   这些限幅/取极值函数原来住在 App/Inc/Tools.h 里，而 Algo 层的 Pid.h 为了用
 *   clamp_f32() 就得 include App 的头 —— 形成"算法层依赖应用层"的反向依赖；
 *   且那个头又 include main.h（→ 整个 HAL），使 Algo 无法脱离 stm32g4xx_hal 编译。
 *
 *   现在函数已全部迁到本文件，**App/Inc/Tools.h 已删除**；
 *   App 侧统一通过 App_Deps.h 登记并 include "Algo_Utils.h"，
 *   依赖方向变成 App → Algo（正确方向）。
 *
 * 本文件只允许依赖 <stdint.h> 这类纯 C 标准库，禁止 include 任何 HAL/芯片头。
 */

#ifndef __ALGO_UTILS_H__
#define __ALGO_UTILS_H__

#include <stdint.h>

/**
 * @brief  把浮点数夹在 [min, max] 之间（到边界就停住）。
 * @note   内联小工具，用于电压/电流/占空比等浮点参数限幅。
 * @param  v    待夹的值。
 * @param  min  下限。
 * @param  max  上限。
 * @return 夹好之后的值。
 */
static inline float clamp_f32(float v, float min, float max)
{
    if (v < min) return min;
    if (v > max) return max;
    return v;
}

/**
 * @brief  把无符号32位整数夹在 [min, max] 之间（到边界就停住）。
 * @note   内联小工具，用于CCR/ARR/计数值等整型参数限幅。
 * @param  v    待夹的值。
 * @param  min  下限。
 * @param  max  上限。
 * @return 夹好之后的值。
 */
static inline uint32_t clamp_u32(uint32_t v, uint32_t min, uint32_t max)
{
    if (v < min) return min;
    if (v > max) return max;
    return v;
}

/**
 * @brief  把有符号整数夹在 [min, max] 之间（到边界就停住）。
 * @note   内联小工具，用于移相角/误差/PI输出等整型参数限幅。
 * @note   形参用 int32_t 而不是 int：**TI C2000(C28x) 上 int 只有 16 位**，
 *         用 int 会把 32 位量静默截断。Algo 层要跨 ST/TI，所以一律用定宽类型。
 * @param  v    待夹的值。
 * @param  min  下限。
 * @param  max  上限。
 * @return 夹好之后的值。
 */
static inline int32_t clamp_i32(int32_t v, int32_t min, int32_t max)
{
    if (v < min) return min;
    if (v > max) return max;
    return v;
}

/**
 * @brief  max3 三数取大
 */
static inline float max3(float a, float b, float c)
{
    float max = a;
    if (b > max) max = b;
    if (c > max) max = c;
    return max;
}

/**
 * @brief  min3 三数取小
 */
static inline float min3(float a, float b, float c)
{
    float min = a;
    if (b < min) min = b;
    if (c < min) min = c;
    return min;
}

/**
 * @brief  DPWM 共模注入
 * @note   注入零点偏移，实现不连续调制
 */
static inline float get_DPWM(float A_in, float B_in, float C_in)
{
    float a = (A_in > 0.0f) ? (1.001f - A_in) : (-A_in);
    float b = (B_in > 0.0f) ? (1.001f - B_in) : (-B_in);
    float c = (C_in > 0.0f) ? (1.001f - C_in) : (-C_in);

    float min = 0.0f, max = 0.0f, z_out = 0.0f;

    (a < b) ? (min = a, max = b) : (min = b, max = a);
    (min > c) ? (min = c) : ((max < c) ? (max = c) : 0.0f);
    max = 1.001f - max;

    z_out = (min <= max) ? min : -max;
    return z_out;
}

#endif /* __ALGO_UTILS_H__ */
