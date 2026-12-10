/*
 * ePWM 驱动（Bsp 层）：把 C2000 的 EPWM 寄存器操作封成"句柄 + 方法"的形式。
 *
 * 定位：只做寄存器级读写、启停与移相，不含任何业务逻辑；
 *       App 层通过 g_pwm[] 取句柄，Algo 层完全不认识本模块。
 * 名词对应：ARR ↔ TBPRD，CCR ↔ CMPA/CMPB，
 *           Stop/Start ↔ AQ 软件强制（AQCSFRC）+ 死区旁路（DBCTL.OUT_MODE）。
 *
 * ⚠ 三条必须记住的约定：
 *   1. g_pwm[] 的下标是"逻辑编号 1~8"（g_pwm[1] 才是 PWM1），g_pwm[0] 空置不用，
 *      目的是和原理图丝印对齐；别按数组习惯从 0 取。
 *   2. Timer_Stop() 会把死区旁路掉（DBCTL.OUT_MODE=0）并强制 A/B 拉低；
 *      Timer_Start() 靠句柄里的 db_ctl_outmode 快照还原，所以
 *      必须先 Timer_Init() 再 Stop，否则快照到的是被旁路后的 0。
 *   3. TBCTR 转一圈是 **TBPRD + 1** 个计数，凡是用到"一圈"的换算都必须 +1，
 *      直接用 TBPRD 会差 1 个计数（10 kHz 下约 0.036°）。
 */

#include "Timer.h"

/* 全局句柄数组定义 */
MyPwm_t g_pwm[TIMER_NUM+1];

/* 基地址表，与 g_pwm[0]~[7] 一一对应 */
static const uint32_t s_pwmBase[TIMER_NUM] =
{ PWM1_BASE, PWM2_BASE, PWM3_BASE
   // , PWM4_BASE,
   //  PWM5_BASE, PWM6_BASE, PWM7_BASE, PWM8_BASE
};

/**
 * @brief  装配单个 ePWM 句柄：只记基地址，不碰硬件。
 * @note   同时把 DBCTL.OUT_MODE（bit0~2）快照进句柄，供 Timer_Start() 还原死区；
 *         这一步必须在任何 Timer_Stop() 之前完成，否则快照到的是被旁路后的 0。
 * @param  hPwm  待装配的句柄；为 NULL 时直接返回。
 * @param  base  模块基地址，取 PWM1_BASE ~ PWM8_BASE。
 * @return 无。
 */
 void Timer_Inits(MyPwm_t *hPwm, uint32_t base)
 {
     if (hPwm == 0) { return; }
     hPwm->base = base;
     // 读取当前DBCTL的OUT_MODE位（bit 0~2）
     hPwm->db_ctl_outmode = (HWREGH(hPwm->base + EPWM_O_DBCTL) & 0x0007U);
 }
 

/**
 * @brief  一次装配全部 ePWM 句柄：把 s_pwmBase[] 依次填进 g_pwm[1] ~ g_pwm[TIMER_NUM]。
 * @note   由 App_Start_Init() 调用一次。s_pwmBase[] 里被注释掉的路数不会装配，
 *         对应 g_pwm[n] 的 base 保持 0 —— 之后对它调任何方法都是空操作（内部判 0 返回）。
 * @return 无。
 */
void Timer_Init(void)
{
    uint16_t i;
    for (i = 0U; i < TIMER_NUM; i++)
    {
        Timer_Inits(&g_pwm[i+1], s_pwmBase[i]);
    }
}

/**
 * @brief  读周期寄存器 TBPRD（对应 STM32 的 ARR）。
 * @note   只读，不改变计数；返回值即 PWM 一个周期的计数值（不含 +1）。
 * @param  hPwm  ePWM 句柄；为 NULL 时返回 0。
 * @return 当前 TBPRD 值，0 ~ 65535。
 */
uint16_t Timer_Get_ARR(MyPwm_t *hPwm)
{
    if (hPwm == 0) { return 0; }
    return EPWM_getTimeBasePeriod(hPwm->base);
}

/**
 * @brief  设置周期寄存器 TBPRD（对应 STM32 的 ARR）。
 * @note   直接写寄存器，计数器在当前周期结束后才按新周期跑；
 *         改 TBPRD 会同时改变同一路 PWM 的开关频率和已写入的比较值含义，
 *         从机移相还要求主/从两路 TBPRD 一致，改完记得回头核对移相。
 * @param  hPwm      ePWM 句柄；为 NULL 时直接返回。
 * @param  New_ARR  新周期值（计数），0 ~ 65535。
 * @return 无。
 */
void Timer_Set_ARR(MyPwm_t *hPwm, uint16_t New_ARR)
{
    if (hPwm == 0) { return; }
    EPWM_setTimeBasePeriod(hPwm->base, New_ARR);
}

/**
 * @brief  读比较寄存器 CMPA / CMPB（对应 STM32 的 CCR）。
 * @note   通道用 driverlib 原生枚举，不需要再强转；读回来的是"当前已装载"的比较值。
 * @param  hPwm      ePWM 句柄；为 NULL 时返回 0。
 * @param  CHANNEL  比较通道，PWM_CHANNEL_A / PWM_CHANNEL_B。
 * @return 该通道的比较值，0 ~ TBPRD。
 */
uint16_t Timer_Get_CCR(MyPwm_t *hPwm, EPWM_CounterCompareModule CHANNEL)
{
    if (hPwm == 0) { return 0; }
    return EPWM_getCounterCompareValue(hPwm->base, CHANNEL);
}

/**
 * @brief  写比较寄存器 CMPA / CMPB（对应 STM32 的 CCR，即占空比）。
 * @note   内部先读 TBPRD 做钳位，New_CCR 超过周期时按 TBPRD 写入 ——
 *         多一层保护是因为控制环算出瞬时值时排序可能反超一圈。
 *         真正装载的时机由 CMPCTL 的 LOADAMODE/LOADBMODE 决定（本工程配的是 CTR=0 装载），
 *         本函数只负责把值写进去，因此可以在控制中断里安全调用。
 * @param  hPwm      ePWM 句柄；为 NULL 时直接返回。
 * @param  CHANNEL   比较通道，PWM_CHANNEL_A / PWM_CHANNEL_B。
 * @param  New_CCR   新比较值（计数），内部会钳到 [0, TBPRD]。
 * @return 无。
 */
void Timer_Set_CCR(MyPwm_t *hPwm, EPWM_CounterCompareModule CHANNEL, uint16_t New_CCR)
{
    if (hPwm == 0) { return; }

    uint16_t period = EPWM_getTimeBasePeriod(hPwm->base);
    if (New_CCR > period) { New_CCR = period; }

    EPWM_setCounterCompareValue(hPwm->base, CHANNEL, New_CCR);
}

/**
 * @brief  封波停机：旁路死区并把 A / B 两路强制拉低（对标 HAL_TIM_PWM_Stop）。
 * @note   做法是"AQ 软件连续强制低 + DBCTL.OUT_MODE=0"，时基、同步脉冲、
 *         ADC 触发都照常跑 —— 所以停机后移相/采样链不会乱，重新 Start 即可无缝恢复。
 * @note   调用前会先刷新句柄里的 db_ctl_outmode 快照，防止外部中途改过死区后还原错值。
 * @param  hPwm  ePWM 句柄；为 NULL 时直接返回。
 * @return 无。
 */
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

/**
 * @brief  恢复 PWM 输出：撤销 AQ 软件强制，并还原死区模式。
 * @note   还原的是 Timer_Stop() 存进句柄的 OUT_MODE 快照，
 *         所以"没 Stop 过就 Start"只会把当前 OUT_MODE 再写一遍，不会改坏配置。
 * @param  hPwm  ePWM 句柄；为 NULL 时直接返回。
 * @return 无。
 */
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

/**
 * @brief  测量 hSlave 相对 hRef（主机）滞后多少度。
 * @note   原理：同步瞬间主机 TBCTR=0、从机 TBCTR=TBPHS，即从机"超前"，
 *         所以按 滞后 = 一圈 − (slave − ref) 反算，跨 0 点靠取模自动正确。
 *         一圈按 **TBPRD + 1** 个计数算。
 * @note   两个 TBCTR 是紧挨着读的，误差 ≈ 两条读指令的间隔（几个 TBCLK，
 *         10 kHz / TBCLK 100 MHz 下约 ±0.1°~±0.4°）；固定读到 0.0° 通常说明
 *         主机根本没发同步脉冲（SYNCOSEL 没配成 CTR=0）。
 * @param  hRef    参考路（主机）句柄。
 * @param  hSlave  被测量路（从机，PHSEN=1）句柄。
 * @return 滞后角，单位"度"，范围 [0, 360)；任一句柄为 NULL 时返回 0。
 */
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

/**
 * @brief  设置 hSlave 相对同步源滞后 DegLag 度（并自动使能 PHSEN）。
 * @note   换算：滞后计数 N = (TBPRD + 1) × 度 / 360，TBPHS = (TBPRD + 1) − N；
 *         N = 0 时 TBPHS 直接写 0（同相），避免写成整圈的 prdCnts。
 * @note   新相位在"下一个同步事件"生效，最迟 1 个 PWM 周期；
 *         想立刻生效：对每个从机各调一次 EPWM_forceSyncPulse()，
 *         或用主机的 EPWM_enableOneShotSync() + EPWM_startOneShotSync()。
 * @note   不使能 PHSEN 的话 TBPHS 写了也不会被装载（SPRUI33H p.2009），
 *         所以本函数末尾无条件调 EPWM_enablePhaseShiftLoad()。
 * @param  hSlave  从机句柄；为 NULL 时返回 0。
 * @param  DegLag  滞后角，单位"度"，超出 [0, 360] 会被钳到边界。
 * @return 实际写入 TBPHS 的计数值（0 ~ TBPRD−1），便于回读/调试。
 */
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
