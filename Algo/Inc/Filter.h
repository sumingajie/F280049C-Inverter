/*
 * 数字滤波器集合（Algo 层）：滑动平均 + 陷波器 + 带通，三套独立结构体。
 *
 * 定位：纯算法，零硬件依赖，只认浮点采样流；谁采样谁调用，模块自己不碰 ADC/定时器。
 *   MovingAvg_t —— 定点窗口长度，窗口满后 O(1) 更新（减旧加新），用于直流量去抖。
 *   Notch_t     —— 二阶 IIR，在 f0 处增益为 0，每个采样周期调一次 Update。
 *   BandPass_t  —— 二阶 IIR 带通，中心频率可运行时改（BandPass_SetFreq）。
 *
 * ⚠ 三条最容易搞错的约定：
 *   1. f0 / fs / bw / fc 单位全部是 **Hz**，且 fs 必须等于真实的采样（调用）频率；
 *      fs 写错等于系数算错，滤波器的实际中心频率会跟着偏。
 *   2. 所有 Update 都要求"每个采样周期恰好调一次"，且与本模块的调用频率一致；
 *      漏调/重复调会直接把相位和幅频特性搞坏。
 *   3. Notch/BandPass 的 Update 不做参数校验：BandPass 在初始化成功前
 *      （is_valid == false）会**原样返回输入**（等于直通），此时别以为它在滤波。
 *      句柄指针一律不判空，传 NULL 会直接 HardFault。
 */

#ifndef __FILTER_H__
#define __FILTER_H__

#include "Algo_Math.h"  /* 数学后端；原来直接 include arm_math.h，TI 平台编不过 */
#include <stdbool.h>
#include <stdint.h>
/*C2000内没有8位的*/
/*=============================================滑动平均滤波器=============================================*/

#define MOVING_AVG_MAX_WINDOW  32    /* 最大窗口大小，按实际需求改 */

/**
 * @brief  滑动平均滤波器（静态环形缓冲区）
 * @note   窗口大小 ≤ MOVING_AVG_MAX_WINDOW；
 *         用 sum 累加和优化，每次更新只做一次加减，不重新求和。
 */
typedef struct {
    float   buffer[MOVING_AVG_MAX_WINDOW];  /* 环形缓冲区 */
    uint16_t window_size;                     /* 实际窗口大小 */
    uint16_t count;                           /* 当前已填充数量 */
    uint16_t index;                           /* 下一个覆盖位置 */
    float   sum;                             /* 窗口内数据总和 */
} MovingAvg_t;

/**
 * @brief  滑动平均初始化
 * @param  n            滤波器句柄
 * @param  window_size  窗口大小（≤ MOVING_AVG_MAX_WINDOW）
 * @return 无。
 */
void MovingAvg_Init(MovingAvg_t *n, uint16_t window_size);

/**
 * @brief  滑动平均更新
 * @param  n       滤波器句柄
 * @param  x      新采样值
 * @return 滤波后的平均值
 */
float MovingAvg_Update(MovingAvg_t *n, float x);

/**
 * @brief  清缓冲区（菜单切换/重新启动时调用）
 * @param  n  滤波器句柄
 * @return 无。
 */
void MovingAvg_Reset(MovingAvg_t *n);

/*=============================================陷波器=============================================*/

/**
 * @brief  数字陷波器（二阶 IIR）
 * @note   传递函数：
 *           H(z) = (b0 + b1*z^-1 + b2*z^-2) / (1 + a1*z^-1 + a2*z^-2)
 *         在 f0 频率处增益为 0（陷波），其他频率几乎无衰减。
 */
typedef struct {
    float b0, b1, b2;    /* 前向系数（分子） */
    float a1, a2;        /* 反馈系数（分母，a0=1 已归一化） */
    float x1, x2;        /* 输入历史：x[n-1], x[n-2] */
    float y1, y2;        /* 输出历史：y[n-1], y[n-2] */
} Notch_t;
/**
 * @brief  陷波器初始化
 * @note   根据陷波频率 f0、采样频率 fs、带宽 bw 计算系数。
 *         r = 1 - π*bw/fs，r 越接近 1，陷波越窄越深。
 * @param  n       陷波器句柄
 * @param  f0      陷波频率，单位 Hz（要滤掉的那个频率）
 * @param  fs      采样频率，单位 Hz
 * @param  bw      -3dB 带宽，单位 Hz（越小陷波越尖锐）
 * @return 无。
 */
void Notch_Init(Notch_t *n, float f0, float fs, float bw);
/**
 * @brief  陷波器更新（每个采样周期调一次）
 * @param  n    陷波器句柄
 * @param  x    当前采样值
 * @return 滤波后的值
 */
float Notch_Update(Notch_t *n, float x);
/**
 * @brief  清陷波器历史状态（菜单切换/重新启动时调用）
 * @param  n  陷波器句柄
 * @return 无。
 */
void Notch_Reset(Notch_t *n);
/*=============================================带通滤波器=============================================*/
/**
 * @brief  数字带通滤波器（二阶 IIR）
 * @note   在 fc 频率处增益最大，其他频率衰减；
 *         Q 值决定带宽（Q 越大越窄）。
 *         支持运行时改频率 BandPass_SetFreq()。
 */
typedef struct {
    float fc;             /* 中心频率 Hz */
    float fs;             /* 采样频率 Hz */
    float Q;              /* 品质因数 */
    float b0, b1, b2;     /* 分子系数 */
    float a1, a2;         /* 分母系数（a0=1） */
    float x1, x2;         /* 输入历史 */
    float y1, y2;         /* 输出历史 */
    bool  is_valid;       /* 参数是否合法 */
} BandPass_t;

/**
 * @brief  带通滤波器初始化
 * @param  n    滤波器句柄
 * @param  fc   中心频率 Hz
 * @param  fs   采样频率 Hz
 * @param  Q    品质因数（越大带宽越窄）
 * @return 无。
 */
void BandPass_Init(BandPass_t *n, float fc, float fs, float Q);

/**
 * @brief  带通滤波器更新
 * @param  n   滤波器句柄
 * @param  x   输入采样值
 * @return 滤波后的值
 */
float BandPass_Update(BandPass_t *n, float x);

/**
 * @brief  清历史状态
 * @param  n  滤波器句柄
 * @return 无。
 */
void BandPass_Reset(BandPass_t *n);

/**
 * @brief  运行时改中心频率（重新算系数）
 * @param  n       滤波器句柄
 * @param  new_fc  新中心频率 Hz
 * @return 成功返回 true，参数非法返回 false
 */
bool BandPass_SetFreq(BandPass_t *n, float new_fc);

#endif /* __FILTER_H__ */
