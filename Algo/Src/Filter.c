#include "Filter.h"
#include <math.h>

/*=============================================滑动平均滤波器=============================================*/

/**
 * @brief  滑动平均初始化
 * @note   静态数组，不用 malloc；
 *         window_size 超过最大值自动截断。
 * @param  n            滤波器句柄
 * @param  window_size  窗口大小
 * @return 无。
 */
void MovingAvg_Init(MovingAvg_t *n, uint16_t window_size)
{
    if (window_size > MOVING_AVG_MAX_WINDOW)
        window_size = MOVING_AVG_MAX_WINDOW;

    n->window_size = window_size;
    n->count       = 0;
    n->index       = 0;
    n->sum         = 0.0f;
}

/**
 * @brief  滑动平均更新
 * @note   窗口未满时直接累加；
 *         窗口满后用"减旧加新"更新 sum，O(1) 复杂度。
 * @param  n   滤波器句柄
 * @param  x   新采样值
 * @return 当前窗口的平均值
 */
float MovingAvg_Update(MovingAvg_t *n, float x)
{
    if (n->count < n->window_size) {
        /* 窗口未满 */
        n->buffer[n->index] = x;
        n->sum += x;
        n->count++;
        n->index = (n->index + 1) % n->window_size;
    } else {
        /* 窗口满：减旧加新 */
        n->sum -= n->buffer[n->index];
        n->buffer[n->index] = x;
        n->sum += x;
        n->index = (n->index + 1) % n->window_size;
    }
    return n->sum / n->count;
}

/**
 * @brief  清缓冲区
 * @param  n  滤波器句柄
 * @return 无。
 */
void MovingAvg_Reset(MovingAvg_t *n)
{
    n->count = 0;
    n->index = 0;
    n->sum   = 0.0f;
}

/*=============================================陷波器=============================================*/

/**
 * @brief  陷波器初始化
 * @note   标准二阶陷波器设计：
 *           ω0 = 2π*f0/fs
 *           r  = 1 - π*bw/fs   （极点半径，决定带宽）
 *         系数：
 *           b0 = 1
 *           b1 = -2*cos(ω0)
 *           b2 = 1
 *           a1 = -2*r*cos(ω0)
 *           a2 = r^2
 * @param  n    陷波器句柄
 * @param  f0   陷波频率 Hz
 * @param  fs   采样频率 Hz
 * @param  bw   -3dB 带宽 Hz
 * @return 无。
 */
void Notch_Init(Notch_t *n, float f0, float fs, float bw)
{
    float omega     = 2.0f * ALGO_PI * f0 / fs;
    float r         = 1.0f - ALGO_PI * bw / fs;
    float cos_omega = Algo_Cos_f32(omega);

    n->b0 = 1.0f;
    n->b1 = -2.0f * cos_omega;
    n->b2 = 1.0f;
    n->a1 = -2.0f * r * cos_omega;
    n->a2 = r * r;

    n->x1 = n->x2 = 0.0f;
    n->y1 = n->y2 = 0.0f;
}

/**
 * @brief  陷波器更新（直接 II 型）
 * @note   y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2]
 *             - a1*y[n-1] - a2*y[n-2]
 * @param  n   陷波器句柄
 * @param  x   当前采样值
 * @return 滤波后的值
 */
float Notch_Update(Notch_t *n, float x)
{
    float y = n->b0 * x
            + n->b1 * n->x1
            + n->b2 * n->x2
            - n->a1 * n->y1
            - n->a2 * n->y2;

    n->x2 = n->x1;
    n->x1 = x;
    n->y2 = n->y1;
    n->y1 = y;

    return y;
}

/**
 * @brief  清历史状态
 * @param  n  陷波器句柄
 * @return 无。
 */
void Notch_Reset(Notch_t *n)
{
    n->x1 = n->x2 = 0.0f;
    n->y1 = n->y2 = 0.0f;
}

/*=============================================带通滤波器=============================================*/

/**
 * @brief  带通滤波器初始化
 * @note   二阶 IIR 带通，系数公式：
 *           ωc = 2π*fc/fs
 *           α  = sin(ωc) / (2*Q)
 *         归一化后直接可用。
 * @param  n   滤波器句柄
 * @param  fc  中心频率 Hz
 * @param  fs  采样频率 Hz
 * @param  Q   品质因数
 * @return 无。
 */
void BandPass_Init(BandPass_t *n, float fc, float fs, float Q)
{
    n->fs = fs;
    n->Q  = Q;
    n->is_valid = false;
    BandPass_SetFreq(n, fc);     /* 复用频率设置逻辑 */
}

/**
 * @brief  运行时改中心频率（重新算系数）
 * @param  n       滤波器句柄
 * @param  new_fc  新中心频率 Hz（必须 >0 且 < fs/2）
 * @return 成功返回 true，参数非法返回 false
 */
bool BandPass_SetFreq(BandPass_t *n, float new_fc)
{
    if (new_fc <= 0 || new_fc >= n->fs / 2.0f) {
        n->is_valid = false;
        return false;
    }
    if (n->Q <= 0) {
        n->is_valid = false;
        return false;
    }

    n->fc = new_fc;

    float omega_c  = 2.0f * ALGO_PI * new_fc / n->fs;
    float alpha     = Algo_Sin_f32(omega_c) / (2.0f * n->Q);
    float cos_omega = Algo_Cos_f32(omega_c);

    /* 系数（未归一化） */
    float b0 = alpha;
    float b1 = 0.0f;
    float b2 = -alpha;
    float a1 = -2.0f * cos_omega;
    float a2 = 1.0f - alpha;

    /* 归一化 */
    float norm = 1.0f + alpha;
    n->b0 = b0 / norm;
    n->b1 = b1 / norm;
    n->b2 = b2 / norm;
    n->a1 = a1 / norm;
    n->a2 = a2 / norm;

    n->is_valid = true;
    return true;
}

/**
 * @brief  带通滤波器更新
 * @note   系数非法时直接返回输入，避免错误输出。
 * @param  n   滤波器句柄
 * @param  x   输入采样值
 * @return 滤波后的值
 */
float BandPass_Update(BandPass_t *n, float x)
{
    if (!n->is_valid) return x;

    float y = n->b0 * x
            + n->b1 * n->x1
            + n->b2 * n->x2
            - n->a1 * n->y1
            - n->a2 * n->y2;

    n->x2 = n->x1;
    n->x1 = x;
    n->y2 = n->y1;
    n->y1 = y;

    return y;
}

/**
 * @brief  清历史状态
 * @param  n  滤波器句柄
 * @return 无。
 */
void BandPass_Reset(BandPass_t *n)
{
    n->x1 = n->x2 = 0.0f;
    n->y1 = n->y2 = 0.0f;
}
