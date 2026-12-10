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

/* ============================================================
 *  ePWM 句柄（替代 STM32 的 TIM_HandleTypeDef）
 *  base : PWM1_BASE ~ PWM8_BASE
 * ============================================================ */
typedef struct
{
    uint32_t base;
    uint16_t db_ctl_outmode;  // 替换原来的 EPWM_DeadbandMode，存DBCTL.OUT_MODE
} MyPwm_t;

/* ePWM 模块总数（F280049C 共 8 路 PWM1~PWM8） */
#define TIMER_NUM            (8U)

/* 全局 8 个句柄数组，Timer_Init 一次装配完成 */
extern MyPwm_t g_pwm[TIMER_NUM+1];

/**
 * @brief  装配单个句柄：仅注入基地址，不碰硬件
 * @param  hPwm : 句柄指针
 * @param  base : PWM1_BASE ~ PWM8_BASE
 */
void Timer_Inits(MyPwm_t *hPwm, uint32_t base);

/**
 * @brief  一次装配全部 8 个 ePWM 句柄（PWM1~PWM8 → g_pwm[0]~[7]）
 */
void Timer_Init(void);

/* 周期寄存器 TBPRD（对应 ARR），原生 uint16_t */
uint16_t Timer_Get_ARR(MyPwm_t *hPwm);
void     Timer_Set_ARR(MyPwm_t *hPwm, uint16_t New_ARR);

/* 比较寄存器 CMPA/CMPB（对应 CCR），通道用原生枚举 */
uint16_t Timer_Get_CCR(MyPwm_t *hPwm, EPWM_CounterCompareModule CHANNEL);
void     Timer_Set_CCR(MyPwm_t *hPwm, EPWM_CounterCompareModule CHANNEL, uint16_t New_CCR);

/*启停 */
void Timer_Stop(MyPwm_t *hPwm);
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
