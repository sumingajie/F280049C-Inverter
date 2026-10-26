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
#define TIMER_MODE_UP          EPWM_COUNTER_MODE_UP        /* 向上计数（锯齿波） */
#define TIMER_MODE_DOWN        EPWM_COUNTER_MODE_DOWN      /* 向下计数 */
#define TIMER_MODE_UP_DOWN     EPWM_COUNTER_MODE_UP_DOWN   /* 上下计数（三角波，推荐） */
#define TIMER_MODE_STOP        EPWM_COUNTER_MODE_STOP_FREEZE /* 停止冻结 */

/* ============================================================
 *  ePWM 句柄（替代 STM32 的 TIM_HandleTypeDef）
 *  base : PWM1_BASE ~ PWM8_BASE
 * ============================================================ */
typedef struct
{
    uint32_t base;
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

/* 启动：模式用原生枚举（可用上面的 TIMER_MODE_xxx 宏传参）；停止冻结 */
void Timer_Start(MyPwm_t *hPwm, EPWM_TimeBaseCountMode mode);
void Timer_Stop(MyPwm_t *hPwm);

#endif /* __TIMER_H__ */
