/*
 * ePWM 驱动头文件（Bsp 层）：句柄定义 + 周期/比较/启停/移相 的接口声明。
 *
 * 命名对应：ARR ↔ TBPRD，CCR ↔ CMPA/CMPB，通道直接用 driverlib 原生枚举，
 *          所以从 STM32 移植过来的调用代码基本只改类型名。
 *
 * ⚠ 两条使用约定：
 *   1. g_pwm[] 按"逻辑编号 1~8"索引（g_pwm[1] 才是 PWM1，g_pwm[0] 空置），
 *      取句柄时别按数组习惯从 0 开始。
 *   2. 移相只在"同 TBPRD、同分频"的两路之间才有意义；
 *      Timer_SetPhaseDeg() 会自动使能 PHSEN，但同步源（主机 SYNCOSEL）要另外配。
 */

#ifndef __TIMER_H__
#define __TIMER_H__

#include <stdint.h>
#include "driverlib/epwm.h"
#include "board.h"
/* ============================================================
 *  通道宏（直接别名原生枚举 EPWM_COUNTER_COMPARE_x，无强转）
 * ============================================================ */
#define PWM_CHANNEL_A   EPWM_COUNTER_COMPARE_A
#define PWM_CHANNEL_B   EPWM_COUNTER_COMPARE_B

/* ============================================================
 *  计数模式宏（直接别名原生枚举 EPWM_TimeBaseCountMode，无强转）
 * ============================================================ */
#define TIMER_MODE_STOP        EPWM_COUNTER_MODE_STOP_FREEZE /* 停止冻结 */

/**
 * @brief  ePWM 句柄（替代 STM32 的 TIM_HandleTypeDef）：只存基地址与死区快照。
 * @note   所有操作都靠 base 直接打寄存器，句柄本身很轻，可以放心按值传递指针；
 *         db_ctl_outmode 是 Timer_Stop() 前记下的 DBCTL.OUT_MODE，
 *         Timer_Start() 靠它把死区原样还原。
 */
typedef struct
{
    uint32_t base;              /* 模块基地址，PWM1_BASE ~ PWM8_BASE */
    uint16_t db_ctl_outmode;    /* DBCTL.OUT_MODE 快照（bit0~2），死区还原用 */
} MyPwm_t;

/* ePWM 模块总数（F280049C 共 8 路 PWM1~PWM8） */
#define TIMER_NUM            (8U)

/* 全局 8 个句柄数组，Timer_Init 一次装配完成 */
extern MyPwm_t g_pwm[TIMER_NUM+1];

/**
 * @brief  装配单个 ePWM 句柄：只注入基地址，不碰硬件。
 * @note   顺带把 DBCTL.OUT_MODE 快照进句柄，供 Timer_Start() 还原死区；
 *         因此必须先装配再调用任何一次 Timer_Stop()。
 * @param  hPwm  句柄指针；为 NULL 时直接返回。
 * @param  base  模块基地址，PWM1_BASE ~ PWM8_BASE。
 * @return 无。
 */
void Timer_Inits(MyPwm_t *hPwm, uint32_t base);

/**
 * @brief  一次装配全部有效 ePWM 句柄（s_pwmBase[i] → g_pwm[i+1]）。
 * @note   只装配 s_pwmBase[] 里填了非 0 基址的那几路，其余 g_pwm[n] 保持 base = 0，
 *         之后对它调任何方法都是空操作。
 * @return 无。
 */
void Timer_Init(void);

/**
 * @brief  读周期寄存器 TBPRD（对应 STM32 的 ARR）。
 * @param  hPwm  ePWM 句柄；为 NULL 时返回 0。
 * @return 当前周期值（计数），0 ~ 65535。
 */
uint16_t Timer_Get_ARR(MyPwm_t *hPwm);

/**
 * @brief  写周期寄存器 TBPRD（对应 STM32 的 ARR）。
 * @note   改 TBPRD 同时改变这一路的开关频率，并影响移相换算（一圈 = TBPRD + 1）；
 *         主从移相的两路必须保持 TBPRD 一致。
 * @param  hPwm      ePWM 句柄；为 NULL 时直接返回。
 * @param  New_ARR   新周期值（计数），0 ~ 65535。
 * @return 无。
 */
void     Timer_Set_ARR(MyPwm_t *hPwm, uint16_t New_ARR);

/**
 * @brief  读比较寄存器 CMPA / CMPB（对应 STM32 的 CCR）。
 * @param  hPwm      ePWM 句柄；为 NULL 时返回 0。
 * @param  CHANNEL   比较通道，PWM_CHANNEL_A / PWM_CHANNEL_B。
 * @return 该通道当前比较值，0 ~ TBPRD。
 */
uint16_t Timer_Get_CCR(MyPwm_t *hPwm, EPWM_CounterCompareModule CHANNEL);

/**
 * @brief  写比较寄存器 CMPA / CMPB（对应 STM32 的 CCR，即占空比）。
 * @note   内部按 TBPRD 钳位，超界值不会写进影子寄存器；
 *         装载时机由 CMPCTL 的 LOADAMODE/LOADBMODE 决定（本工程为 CTR=0）。
 * @param  hPwm      ePWM 句柄；为 NULL 时直接返回。
 * @param  CHANNEL   比较通道，PWM_CHANNEL_A / PWM_CHANNEL_B。
 * @param  New_CCR   新比较值（计数），超界按 TBPRD 处理。
 * @return 无。
 */
void     Timer_Set_CCR(MyPwm_t *hPwm, EPWM_CounterCompareModule CHANNEL, uint16_t New_CCR);

/**
 * @brief  封波停机：旁路死区 + A/B 强制拉低，时基与 ADC 触发保持运行。
 * @param  hPwm  ePWM 句柄；为 NULL 时直接返回。
 * @return 无。
 */
void Timer_Stop(MyPwm_t *hPwm);

/**
 * @brief  恢复 PWM 输出：撤销 AQ 软件强制并按快照还原死区模式。
 * @param  hPwm  ePWM 句柄；为 NULL 时直接返回。
 * @return 无。
 */
void Timer_Start(MyPwm_t *hPwm);
/* ============================================================
 *  相位（移相）：以“提供同步脉冲”的那一路为参考
 *  原理（SPRUI33H p.2056）：同步事件发生时 TBCTR 被装入 TBPHS，
 *  所以从机计数器比主机“超前” TBPHS 个计数；
 *  换算成“滞后”：滞后计数 N = (TBPRD + 1) − TBPHS。
 *  前提：两路 TBPRD / 分频一致，且主机已配 Sync Out Pulse = CTR=0，
 *        从机 PHSEN=1（本文件的 Set 函数会自动置 PHSEN）。
 * ============================================================ */

/**
 * @brief  测量 hSlave 相对 hRef 滞后多少度
 * @param  hRef   : 参考路句柄（主机，即 SYNCOSEL = CTR=0 的那一路）
 * @param  hSlave : 被测量路句柄（从机，PHSEN=1）
 * @return 滞后角，单位“度”，范围 [0, 360)
 * @note   1) 两路必须同 TBPRD、同分频，否则结果无意义；
 *         2) 实现是“紧挨着读两个 TBCTR 再相减”，误差 ≈ 两条读指令的间隔
 *            （几个 TBCLK；10 kHz / TBCLK 100 MHz 下约 ±0.1°~±0.4°）；
 *         3) 固定返回 0.0° 通常说明根本没有同步脉冲
 *            （主机 Sync Out Pulse 没配成 “counter equals zero”）。
 */
float32_t Timer_GetPhaseDeg(MyPwm_t *hRef, MyPwm_t *hSlave);

/**
 * @brief  设置 hSlave 相对同步源的相位滞后角（并自动使能 PHSEN）
 * @param  hSlave : 从机句柄
 * @param  DegLag : 滞后角，单位“度”，建议 0~360（0 = 同相；360 按一整圈处理）
 * @return 实际写入 TBPHS 的计数值（0 ~ TBPRD），便于回读/调试
 * @note   1) 新相位在“下一个同步事件”生效，最迟 1 个 PWM 周期；
 *            想立刻生效：对每个从机各调一次 EPWM_forceSyncPulse()，
 *            或用主机的“一次性同步”：
 *            EPWM_enableOneShotSync(master) + EPWM_startOneShotSync(master)；
 *         2) 换算：N = (TBPRD+1) × 度 / 360，TBPHS = (TBPRD+1) − N；
 *            例：TBPRD=10000、10 kHz、滞后 30 us → N=3000 → TBPHS=7001。
 */
uint16_t Timer_SetPhaseDeg(MyPwm_t *hSlave, float32_t DegLag);

#endif /* __TIMER_H__ */
