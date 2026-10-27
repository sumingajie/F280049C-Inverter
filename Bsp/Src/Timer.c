#include "Timer.h"

/* 全局句柄数组定义 */
MyPwm_t g_pwm[TIMER_NUM+1];

/* 基地址表，与 g_pwm[0]~[7] 一一对应 */
static const uint32_t s_pwmBase[TIMER_NUM] =
{ PWM1_BASE, PWM2_BASE, PWM3_BASE
   // , PWM4_BASE,
   //  PWM5_BASE, PWM6_BASE, PWM7_BASE, PWM8_BASE
};

/* ============================================================
 *  装配单个句柄
 * ============================================================ */
void Timer_Inits(MyPwm_t *hPwm, uint32_t base)
{
    if (hPwm == 0) { return; }
    hPwm->base = base;
}

/* ============================================================
 *  一次装配 8 个：循环把基地址填进 g_pwm[]
 * ============================================================ */
void Timer_Init(void)
{
    uint16_t i;
    for (i = 0U; i < TIMER_NUM; i++)
    {
        Timer_Inits(&g_pwm[i+1], s_pwmBase[i]);
    }
}

/* 获取周期 TBPRD（ARR） */
uint16_t Timer_Get_ARR(MyPwm_t *hPwm)
{
    if (hPwm == 0) { return 0; }
    return EPWM_getTimeBasePeriod(hPwm->base);
}

/* 设置周期 TBPRD（ARR），直接传原生 uint16_t */
void Timer_Set_ARR(MyPwm_t *hPwm, uint16_t New_ARR)
{
    if (hPwm == 0) { return; }
    EPWM_setTimeBasePeriod(hPwm->base, New_ARR);
}

/* 获取比较值 CMPA/CMPB（CCR） */
uint16_t Timer_Get_CCR(MyPwm_t *hPwm, EPWM_CounterCompareModule CHANNEL)
{
    if (hPwm == 0) { return 0; }
    return EPWM_getCounterCompareValue(hPwm->base, CHANNEL);
}

/* 设置比较值 CMPA/CMPB（CCR=占空比），钳位到周期内，无强转 */
void Timer_Set_CCR(MyPwm_t *hPwm, EPWM_CounterCompareModule CHANNEL, uint16_t New_CCR)
{
    if (hPwm == 0) { return; }

    uint16_t period = EPWM_getTimeBasePeriod(hPwm->base);
    if (New_CCR > period) { New_CCR = period; }

    EPWM_setCounterCompareValue(hPwm->base, CHANNEL, New_CCR);
}

/* 启动：按原生计数模式开始计数 */
void Timer_Start(MyPwm_t *hPwm, EPWM_TimeBaseCountMode mode)
{
    if (hPwm == 0) { return; }
    EPWM_setTimeBaseCounterMode(hPwm->base, mode);
}

/* 停止：冻结计数器 */
void Timer_Stop(MyPwm_t *hPwm)
{
    if (hPwm == 0) { return; }
    EPWM_setTimeBaseCounterMode(hPwm->base, EPWM_COUNTER_MODE_STOP_FREEZE);
}
