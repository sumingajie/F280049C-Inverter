/*
 * Algo 层的数学后端：把"用哪家的三角函数库"收在这一处。
 *
 * 为什么要它：Algo 层的目标是可以同时编到两个平台 ——
 *   · ST：STM32G4 + CMSIS-DSP
 *   · TI：C2000(C28x) + 标准数学库 / TI 自有库
 * 原来 Sin.h / Qpr.h / Filter.h 直接 include "arm_math.h"，
 * 函数体里直接用 arm_sin_f32() / arm_cos_f32() / PI ——
 * 这三个符号只有 ARM 侧有，搬到 TI 上必然编译失败。
 *
 * 用法：Algo 里一律只用 Algo_Sin_f32() / Algo_Cos_f32() / ALGO_PI，
 *       不要再直接碰 arm_math.h 里的符号。
 *
 * 后端选择（自动判断 + 可强制覆盖）：
 *   · 默认：编译器定义了 __ARM_ARCH（ARM GCC/armclang）→ CMSIS-DSP；
 *           其它平台（TI C2000、PC 上跑仿真）→ 标准 <math.h>。
 *   · 强制：-DALGO_MATH_STD 用标准库；-DALGO_MATH_CMSIS 用 CMSIS-DSP。
 *   · App 侧一般不用直接管这两个宏：App_Deps.h 里有 APP_PLATFORM → 后端的自动映射。
 *
 * 注意：STM32 侧仍走 CMSIS-DSP（查表法），所以本文件**不改变现有数值行为**；
 *       它只是把"平台差异"从 Algo 的业务代码里挪到了这里。
 */

#ifndef __ALGO_MATH_H__
#define __ALGO_MATH_H__

#include <stdint.h>
#include <stddef.h>   // 新增，提供 NULL

/**
 * @brief  π 的近似值，统一用 float 常量（3.14159265358979f）。
 * @note   提供 #ifndef 保护，外部可以用 -DALGO_PI=... 覆盖成更高精度的版本；
 *         算法层一律用它，不要再用各家的 PI / M_PI 宏。
 */
#ifndef ALGO_PI
#define ALGO_PI   3.14159265358979f
#endif

#if defined(ALGO_MATH_CMSIS) || (!defined(ALGO_MATH_STD) && defined(__ARM_ARCH))

  /* ---------- STM32 / ARM：CMSIS-DSP（256 点查表，精度约 1e-4，比 sinf 快） ---------- */
  #include "arm_math.h"

  /**
   * @brief  正弦（弧度），ARM 侧走 CMSIS-DSP 的 256 点查表。
   * @note   精度约 1e-4、比 sinf 快；参数是弧度，不是度。
   * @param  x  角度，单位 rad。
   * @return sin(x)。
   */
  #define Algo_Sin_f32(x)   arm_sin_f32(x)

  /**
   * @brief  余弦（弧度），ARM 侧走 CMSIS-DSP 的 256 点查表。
   * @param  x  角度，单位 rad。
   * @return cos(x)。
   */
  #define Algo_Cos_f32(x)   arm_cos_f32(x)

#else
//TI使用__sin(x)比sinf(x)更加快
  /* ---------- TI C2000 / PC 仿真：标准 C 数学库 ---------- */
  #include <math.h>

  /**
   * @brief  正弦（弧度），TI C2000 侧走编译器内建 __sin()。
   * @note   内建指令比库函数 sinf() 快，但**不做参数归一化**，
   *         传进来的弧度最好自己先收敛到 [-π, π]，否则精度会掉。
   * @param  x  角度，单位 rad。
   * @return sin(x)。
   */
  #define Algo_Sin_f32(x)   __sin(x)

  /**
   * @brief  余弦（弧度），TI C2000 侧走编译器内建 __cos()。
   * @param  x  角度，单位 rad。
   * @return cos(x)。
   */
  #define Algo_Cos_f32(x)   __cos(x)

#endif

#endif /* __ALGO_MATH_H__ */
