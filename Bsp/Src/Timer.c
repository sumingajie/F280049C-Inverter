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
     // 读取当前DBCTL的OUT_MODE位（bit 0~2）
     hPwm->db_ctl_outmode = (HWREGH(hPwm->base + EPWM_O_DBCTL) & 0x0007U);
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

/* ============================================================
 *  停止：AQCSFRC强制A、B相拉低，旁路死区（推荐待机封波，保留时基/同步/ADC触发）
 *  对标HAL_TIM_PWM_Stop + HAL_TIMEx_PWMN_Stop
 * ============================================================ */
 void Timer_Stop(MyPwm_t *hPwm)
 {
   if (hPwm == 0) { return; }

   // 刷新保存当前OUT_MODE，防止外部中途改过死区
   hPwm->db_ctl_outmode = (HWREGH(hPwm->base + EPWM_O_DBCTL) & 0x0007U);

   // 旁路死区：OUT_MODE = 0
   EALLOW;
   HWREGH(hPwm->base + EPWM_O_DBCTL) &= ~(0x0007U);
   EDIS;

   // A、B强制低
   EPWM_setActionQualifierContSWForceAction(hPwm->base, EPWM_AQ_OUTPUT_A, EPWM_AQ_SW_OUTPUT_LOW);
   EPWM_setActionQualifierContSWForceAction(hPwm->base, EPWM_AQ_OUTPUT_B, EPWM_AQ_SW_OUTPUT_LOW);
 }

 /* ============================================================
 *  恢复PWM输出：撤销软件强制，还原死区模式
 * ============================================================ */
void Timer_Start(MyPwm_t *hPwm)
{
   if (hPwm == 0) { return; }

   // 取消AQ强制
   EPWM_setActionQualifierContSWForceAction(hPwm->base, EPWM_AQ_OUTPUT_A, EPWM_AQ_SW_DISABLED);
   EPWM_setActionQualifierContSWForceAction(hPwm->base, EPWM_AQ_OUTPUT_B, EPWM_AQ_SW_DISABLED);
   // 恢复原来的OUT_MODE
   EALLOW;
   HWREGH(hPwm->base + EPWM_O_DBCTL) &= ~(0x0007U);
   HWREGH(hPwm->base + EPWM_O_DBCTL) |= (hPwm->db_ctl_outmode & 0x0007U);
   EDIS;
}

/* ============================================================
 *  相位（移相）
 *  参考手册 SPRUI33H：
 *    p.2056  TBPHS：同步事件发生时 TBCTR ← TBPHS
 *    p.2009  TBCTL[PHSEN]：=1 才允许装载；TBCTL[SYNCOSEL] 选同步脉冲源
 *  记法：同步瞬间主机 TBCTR=0、从机 TBCTR=TBPHS，
 *        即从机计数器“超前” TBPHS 个计数，
 *        所以【滞后 N 个计数】  ⇔  TBPHS = (TBPRD + 1) − N。
 * ============================================================ */

/* ------------------------------------------------------------
 *  测量：hSlave 相对 hRef（主机）滞后多少度
 * ------------------------------------------------------------ */
float32_t Timer_GetPhaseDeg(MyPwm_t *hRef, MyPwm_t *hSlave)
{
    uint16_t ctrRef, ctrSlave;
    uint32_t prdCnts, lagCnt;
    int32_t  diff;

    if ((hRef == 0) || (hSlave == 0)) { return 0.0f; }

    /* 向上计数一圈 = TBPRD + 1 个 TBCLK（不是 TBPRD） */
    prdCnts = (uint32_t)HWREGH(hRef->base + EPWM_O_TBPRD) + 1U;

    /* 两个 16 位读紧挨着执行，读取间隔 = 几个 TBCLK，即测量误差来源 */
    ctrRef   = HWREGH(hRef->base   + EPWM_O_TBCTR);
    ctrSlave = HWREGH(hSlave->base + EPWM_O_TBCTR);

    /* 从机的“超前量” = slave − ref（按一圈取模，跨 0 点也正确） */
    diff = (int32_t)ctrSlave - (int32_t)ctrRef;
    if (diff < 0) { diff += (int32_t)prdCnts; }

    /* 滞后量 = 一圈 − 超前量；超前量为 0 时是同相（0° 而不是 360°） */
    lagCnt = prdCnts - (uint32_t)diff;
    if (lagCnt >= prdCnts) { lagCnt = 0U; }

    return ((float32_t)lagCnt * 360.0f) / (float32_t)prdCnts;
}

/* ------------------------------------------------------------
 *  设置：让 hSlave 相对同步源滞后 DegLag 度
 * ------------------------------------------------------------ */
uint16_t Timer_SetPhaseDeg(MyPwm_t *hSlave, float32_t DegLag)
{
    uint32_t prdCnts, lagCnt;
    uint16_t phase;

    if (hSlave == 0) { return 0U; }

    prdCnts = (uint32_t)HWREGH(hSlave->base + EPWM_O_TBPRD) + 1U;

    /* 角度限幅到 [0, 360] */
    if (DegLag < 0.0f)   { DegLag = 0.0f;   }
    if (DegLag > 360.0f) { DegLag = 360.0f; }

    /* 滞后角 → 滞后计数（四舍五入） */
    lagCnt = (uint32_t)(((float32_t)prdCnts * DegLag) / 360.0f + 0.5f);
    if (lagCnt >= prdCnts) { lagCnt = prdCnts - 1U; }

    /* 滞后 N 个计数 ⇔ TBPHS = 一圈 − N；N=0 时 TBPHS=0（同相） */
    phase = (lagCnt == 0U) ? 0U : (uint16_t)(prdCnts - lagCnt);

    EPWM_setPhaseShift(hSlave->base, phase);

    /* 关键：不使能 PHSEN 的话，TBPHS 写了也不会被装载（手册 p.2009） */
    EPWM_enablePhaseShiftLoad(hSlave->base);

    return phase;
}
