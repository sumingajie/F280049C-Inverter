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
 *   4. 结构体里的 Target / Error 是历史遗留字段，Init 与 Update **都不读写**它们；
 *      误差每拍由调用方传参，想改目标值改调用方，不要指望控制器自己记住。
 */

#ifndef __PID_H__
#define __PID_H__


#include <math.h>
#include "Algo_Utils.h"   /* 限幅工具（原在 App 层的 Tools.h，已迁移到 Algo 并删除该文件） */
/**
 * @brief  位置式 PI 控制器对象。
 * @note   一个实例对应一个闭环；所有状态都放在结构体里，所以全工程可以并存多个。
 * @note   Target / Error 两个字段是 STM32 那版留下的，当前的 PI_Init / PI_Update
 *         **都不读写它们**（误差每拍由外部传参），别指望 PI_t 自己记住目标值。
 */
typedef struct
{
    float Kp;       /* 比例系数，无量纲 */
    float Ki;       /* 积分系数，量纲 = 输出/(误差·秒) */
    float Ts;       /* 采样周期，单位 **秒**（20 kHz 控制环填 1/20e3） */
    float Target;   /* 目标值（当前实现未使用） */
    float Error;    /* 误差（当前实现未使用） */

    float I_Out;    /* 积分项累加值（位置式的核心状态） */
    float Out;      /* 控制器输出（限幅前的原始值） */
    float Out_Min;  /* 输出下限，PI_Update 末尾按它钳位 */
    float Out_Max;  /* 输出上限，PI_Update 末尾按它钳位 */
} PI_t;

/**
 * @brief  PI 控制器初始化：装入系数与输出限幅，积分项和输出清零。
 * @note   Ts 单位是**秒**，不是毫秒、也不是中断拍数；
 *         限幅分两层，这里给的是"最终输出"边界，积分项边界在 PI_Update 的 Max/Min。
 * @param  PI_s      PI 控制器对象指针（必须是静态/全局对象，本模块不做动态分配）。
 * @param  kp        比例系数。
 * @param  ki        积分系数。
 * @param  Ts        采样周期，单位 s。
 * @param  Out_Min   输出下限。
 * @param  Out_Max   输出上限。
 * @return 无。
 */
void PI_Init(PI_t *PI_s,float kp, float ki,float Ts,float Out_Min,float Out_Max);

/**
 * @brief  PI 控制器单拍计算：先积分并限幅，再算输出并二次限幅。
 * @note   位置式：I_Out 在结构体里累加，因此"每个控制周期恰好调一次"是硬约束，
 *         漏调一拍少积一次分、多调一拍多积一次。
 * @param  PI_s   PI 控制器对象指针。
 * @param  error  当前偏差 = 目标值 − 反馈值。
 * @param  Max    积分项上限（抗饱和用）。
 * @param  Min    积分项下限。
 * @return 限幅后的控制器输出，范围 [Out_Min, Out_Max]。
 */
float PI_Update(PI_t *PI_s,float error,float Max,float Min);

#endif
