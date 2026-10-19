/*
 * 位置式 PI 控制器（Algo 层）：单个 PI_t 结构体 + Init / Update 两个函数。
 *
 * 定位：纯算法，零硬件依赖（限幅来自 Algo_Utils.h，数学来自标准 math.h）。
 * 用在哪：App/Src/DCDC.c 的 Buck/Boost/LLC/DAB 等电压电流环，
 *         以及 ACDC 的直流外环；都是先把 PI_t 当成员挂进句柄、再按拍调用。
 *
 * ⚠ 四条必须记住的约定：
 *   1. 位置式：I_Out 在结构体里累加，所以"每个控制周期恰好调一次"是硬约束；
 *      漏调一拍就少积一次分，多调一拍就多积一次。
 *   2. Ts 单位是 **秒**（DCDC 里传 1/20e3，即 20 kHz 的拍），不是毫秒、不是拍数。
 *   3. 积分和输出套了两层限幅：Update 的 Max/Min 限积分项，
 *      PI_Init 的 Out_Min/Out_Max 限最终输出；两套边界别只改一处。
 *   4. PI_Init 会对 Target 取绝对值（fabs），传负数进去不会保留符号；
 *      结构体里也没有 Error 字段的赋值点，error 每拍从外部传入。
 */

#ifndef __PID_H__
#define __PID_H__


#include <math.h>
#include "Algo_Utils.h"   /* 限幅工具（原在 App 层的 Tools.h，已迁移到 Algo 并删除该文件） */
// 位置式PI控制器结构体（独立分开，避免变量污染）
typedef struct
{
    float Kp;
    float Ki;
    float Ts;       // 采样周期
    float Target;
    float Error;

    float I_Out;    // 积分项
    float Out;      // 控制器输出
    float Out_Min;
    float Out_Max;
} PI_t;

void PI_Init(PI_t *PI_s,float kp, float ki, float Target ,float Ts,float Out_Min,float Out_Max);
float PI_Update(PI_t *PI_s,float error,float Max,float Min);

#endif
