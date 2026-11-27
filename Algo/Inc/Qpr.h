/*
 * 准比例谐振（QPR）控制器（Algo 层）：交流量的"无静差"内环调节器。
 *
 * 定位：纯算法，零硬件依赖；和 Algo/Inc/Pid.h 是一个套路（Init / Update / Reset）。
 * 用在哪：App/Src/DCAC.c 的三个交流闭环（三线/四线/DPWM）都通过句柄里的
 *         qpr_upd 函数指针调用它；ACDC 的交流内环也预留了同样的挂载点。
 *
 * ⚠ 四条使用要点：
 *   1. 单位：kp、kr 是无量纲增益；wo（谐振角频率）、wc（截止角频率）单位是
 *      **rad/s**，不是 Hz —— 50 Hz 对应 314.16，要用 2πf 自己算；
 *      ts 单位是 **秒**（建议 1e-4 ~ 5e-4）。
 *   2. QPR_Init 对 kp/kr/wo/wc/ts 全部取 fabs，所以传负数不会报错、
 *      而是被悄悄变成正数；参数非法（如 ts <= 0）由内部兜底成 1e-6。
 *   3. 输出**不做限幅**（结构体里的 out_min/out_max 目前没人读，限幅在最终写
 *      CCR 的地方做）。指望这里兜底会漏保护。
 *   4. 和 PI 一样是二阶差分方程、带历史状态：每个采样周期调一次 Update，
 *      Reset() 只清误差/输出历史，不清 kp/kr 等系数。
 */

#ifndef __QPR_H__
#define __QPR_H__

#include "Algo_Math.h"  /* 数学后端；原来直接 include arm_math.h，TI 平台编不过 */
#include <stdint.h>  // 增强平台兼容性（原来还 include 了 "main.h"，会把 HAL 拖进算法层）

/**
 * @brief PR控制器结构体定义
 */
// 注：若原代码中PR_Controller结构体未定义，需确保结构体字段如下（与PR兼容，无需新增字段）
 typedef struct {
     float kp, kr;       // 比例增益、谐振增益
     float wo, wc;       // 谐振角频率、截止角频率
     float ts;           // 采样时间
     float out_min, out_max; // 输出限幅
     float b0, b1, b2;   // 分子系数
     float a1, a2;       // 分母系数（a0=1）
     float error_1, error_2; // 误差历史（e[k-1], e[k-2]）
     float output_1, output_2; // 输出历史（y[k-1], y[k-2]）
 } QPR_t; 
 
void QPR_Init(QPR_t* qpr, float kp, float kr, float wo, float wc, float ts);
uint16_t QPR_LimitIsSet(QPR_t* qpr, float out_min, float out_max);
float QPR_Update(QPR_t* qpr, float error);
void QPR_Reset(QPR_t* qpr);

#endif
