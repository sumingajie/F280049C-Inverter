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
 * @brief  QPR（准比例谐振）控制器对象：二阶离散 IIR，一个实例对应一个谐振频率。
 * @note   kp/kr/wo/wc/ts 是"参数"，b0~a2 是由它们算出来的"系数"，
 *         error_1/error_2 与 output_1/output_2 是差分方程的历史状态 ——
 *         三者混在一个结构体里，所以调参之后必须重新 QPR_Init()，
 *         单独改 kp 字段不会重算系数。
 */
 typedef struct {
     float kp, kr;       /* 比例增益、谐振增益（无量纲） */
     float wo, wc;       /* 谐振角频率、截止角频率（rad/s，不是 Hz） */
     float ts;           /* 采样周期，单位 s */
     float out_min, out_max; /* 输出限幅（由 QPR_LimitIsSet 写入） */
     float b0, b1, b2;   /* 分子系数 */
     float a1, a2;       /* 分母系数（a0 = 1 已归一化） */
     float error_1, error_2; /* 误差历史 e[k-1], e[k-2] */
     float output_1, output_2; /* 输出历史 y[k-1], y[k-2] */
 } QPR_t; 

/**
 * @brief  QPR 控制器初始化：取参数绝对值 → 算离散系数 → 清历史状态。
 * @note   设计思路：双线性变换得到二阶差分方程，kr 与 wc 在分子上耦合，
 *         分母比普通 PR 少一个 wc² 项 —— 这就是"准"谐振的由来（有限增益、有限带宽）。
 * @param  qpr  QPR 控制器对象指针。
 * @param  kp   比例增益（绝对值为准）。
 * @param  kr   谐振增益（绝对值为准，过大易谐振）。
 * @param  wo   谐振角频率，单位 rad/s（50 Hz 填 314.16）。
 * @param  wc   截止角频率，单位 rad/s，直接决定带宽（越大越宽容）。
 * @param  ts   采样周期，单位 s（建议 1e-4 ~ 5e-4）。
 * @return 无。
 */
void QPR_Init(QPR_t* qpr, float kp, float kr, float wo, float wc, float ts);

/**
 * @brief  设置输出限幅上下限，并返回"到底有没有开限幅"。
 * @note   两个上限写反了会自动交换；两者同时为 0 视为"不设限幅"。
 * @param  qpr      QPR 控制器对象指针；为 NULL 时返回 0。
 * @param  out_min  输出下限。
 * @param  out_max  输出上限。
 * @return 0 = 限幅未设置（两者都为 0）；1 = 限幅已生效。
 */
uint16_t QPR_LimitIsSet(QPR_t* qpr, float out_min, float out_max);

/**
 * @brief  QPR 控制器单拍计算：按二阶差分方程求输出，可选限幅。
 * @note   有历史状态，每个控制周期恰好调一次；限幅生效与否取决于
 *         之前有没有调过 QPR_LimitIsSet()。
 * @param  qpr    QPR 控制器对象指针。
 * @param  error  当前误差 = 目标值 − 反馈值。
 * @return 本拍控制器输出（限幅后）。
 */
float QPR_Update(QPR_t* qpr, float error);

/**
 * @brief  清控制器历史状态（输出与误差历史），系数与限幅保持不变。
 * @note   用于启动或故障恢复；不清的话上一次的残值会带进新过程，第一拍就有冲击。
 * @param  qpr  QPR 控制器对象指针。
 * @return 无。
 */
void QPR_Reset(QPR_t* qpr);

#endif
