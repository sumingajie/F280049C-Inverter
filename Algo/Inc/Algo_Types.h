/*
 * Algo_Types.h —— 算法层的整型别名入口（跨平台：STM32 / TI C2000）。
 *
 * 为什么需要这个文件（这是 C28x 的芯片特性，不是 CCS 的 bug）：
 *   C28x(C2000) 是 16 位字寻址内核，**没有真正的 8 位类型**。
 *   TI 的 <stdint.h> 因此按实现故意不定义 uint8_t / int8_t，
 *   直接 #include <stdint.h> 后用 uint8_t，cl2000 会报：
 *       error: identifier "uint8_t" is undefined
 *   C2000Ware 自己也是这么处理的 —— driverlib 的 inc/hw_types.h 里就是
 *       typedef uint16_t uint8_t;  typedef int16_t int8_t;
 *   本文件照抄这个官方做法，把差异收在一处，算法层其余代码不用改。
 *
 * 用法：算法层要 8 位整型时，include 本文件，不要只 include <stdint.h>。
 *       在 STM32 / PC 上 __TMS320C2000__ 未定义，本文件退化为仅仅 include
 *       <stdint.h>，uint8_t 仍是标准库里的真正 8 位类型。
 */
#ifndef __ALGO_TYPES_H__
#define __ALGO_TYPES_H__

#include <stdint.h>

#if defined(__TMS320C2000__)
  /*
   * C2000：<stdint.h> 不提供 8 位类型，用 16 位顶替（与 hw_types.h 一致）。
   * 注意：如果同一个 .c 里既 include 了本文件又 include 了 driverlib.h，
   *       TI 编译器只会给 "typedef name has already been declared
   *       (with same type)" 的 warning —— 两边类型完全相同（uint16_t /
   *       int16_t），不存在 ABI 差异，可以忽略。
   */
  #ifndef ALGO_8BIT_TYPES_TYPEDEFED
  #define ALGO_8BIT_TYPES_TYPEDEFED
  /**
   * @brief  用 16 位类型顶替 8 位无符号整型（C28x 没有真正的 8 位字）。
   * @note   与 C2000Ware 的 hw_types.h 完全一致，所以两边同时 include 只会
   *         报"重复声明同类型"的 warning，不存在 ABI 差异，可以忽略。
   */
  typedef uint16_t uint8_t;
  /**
   * @brief  用 16 位类型顶替 8 位有符号整型（C28x 上没有 8 位字寻址）。
   * @note   取值范围因此变成 -32768 ~ 32767，做累加/移位时要留意不会像真 8 位那样回绕。
   */
  typedef int16_t  int8_t;
  #endif
#endif

#endif /* __ALGO_TYPES_H__ */
