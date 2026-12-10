/*
 * CMPSS 比较器保护链路（Bsp 层）：片上比较器 → ePWM TripZone 的过流/过压封波。
 *
 * 定位：只做"阈值下发 + 跳闸标志清理 + CBC 计数"，保护策略（用几路、阈值多少）
 *       由 App 层决定；本文件不认识业务，也不做延时以外的等待。
 * 数据结构：s_cmpssBase[] / s_pwmBase[] 两张固定 8 项的表完成"比较器 ↔ ePWM"配对，
 *           基址填 0 的项视为未启用，所有循环都会跳过。
 *
 * ⚠ 四条必须记住的约定：
 *   1. CBC（cycle-by-cycle）是"本周期封波、下周期自动恢复"，只有 OSHT（one-shot）
 *      才会锁存停机、必须调 Comper_ClearTripFlags() 才能解除。
 *   2. TZFRC 受 EALLOW 保护，软件强制跳闸必须 EALLOW/EDIS 包起来，否则写入无效。
 *   3. CBC 计数是"边沿计数"：只在 0→1 时 +1，跳闸持续期间不会重复累加，
 *      所以 Comper_CheckCBCTrip() 必须周期性调用（主循环即可，不必进中断）。
 *   4. 清标志前要确认故障已消失，否则刚清完立刻又被硬件重新置位。
 */

#include "Comper.h"
#include "device.h"
#include <math.h>

/* 最大支持通道数，固定 8 路，与定时器数量对齐 */
#define COMPER_MAX_CH       8U

/* 基地址表：用几路填几路，未使用的保持 0 即可，自动跳过 */
static const uint32_t s_cmpssBase[COMPER_MAX_CH] =
{
    CMPSS1_BASE,
    CMPSS2_BASE,
    CMPSS3_BASE,
    0U, 0U, 0U, 0U, 0U
};

static const uint32_t s_pwmBase[COMPER_MAX_CH] =
{
    EPWM1_BASE,
    EPWM2_BASE,
    EPWM3_BASE,
    0U, 0U, 0U, 0U, 0U
};

/* CBC 计数、状态、阈值数组，固定 8 路 */
static uint32_t s_cbcCount[COMPER_MAX_CH];
static uint16_t s_cbcLastFlag[COMPER_MAX_CH];
static uint32_t s_cbcTripThreshold[COMPER_MAX_CH];

/**
 * @brief  内部辅助：用 CMPSS 基地址反查它在配对表里的下标。
 * @note   只做线性查表，8 项最多 8 次比较，可放心在主循环里调；
 *         找不到时返回 0xFFFF 作为"无效下标"，调用方用 >= COMPER_MAX_CH 判断。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @return 下标 0 ~ COMPER_MAX_CH-1；未收录的基址返回 0xFFFF。
 */
static uint16_t Comper_FindIndex(uint32_t CMPSS_Base)
{
    uint16_t i;
    for (i = 0U; i < COMPER_MAX_CH; i++)
    {
        if (s_cmpssBase[i] == CMPSS_Base)
        {
            return i;
        }
    }
    return 0xFFFFU;
}

/**
 * @brief  初始化单路 CMPSS：清除上电残留的锁存与跳闸标志。
 * @note   内部就是 Comper_ClearTripFlags()，单独留一个入口是为了"初始化"语义清晰、
 *         也方便以后往这里加滤波/滞环等一次性配置。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @param  EPWM_Base   与它配对的 ePWM 模块基地址。
 * @return 无。
 */
void Comper_Inits(uint32_t CMPSS_Base, uint32_t EPWM_Base)
{
    Comper_ClearTripFlags(CMPSS_Base, EPWM_Base);
}

/**
 * @brief  批量初始化所有已配置的 CMPSS 保护链路。
 * @note   全局只做一次上电延时（1 ms，等 CMPSS 内部 DAC 与比较器稳定），
 *         然后逐路清标志；基址为 0 的未启用通道自动跳过。
 * @note   由 App_Start_Init() 在 Timer_Init() 之前调用，保证第一次开波时保护已就绪。
 * @return 无。
 */
void Comper_Init(void)
{
    uint16_t i;

    /* 全局只等一次：DAC 和比较器上电稳定 */
    DEVICE_DELAY_US(1000U);

    /* 逐路初始化，无效通道跳过 */
    for (i = 0U; i < COMPER_MAX_CH; i++)
    {
        if (s_cmpssBase[i] != 0U && s_pwmBase[i] != 0U)
        {
            Comper_Inits(s_cmpssBase[i], s_pwmBase[i]);
        }
    }
}

/**
 * @brief  设置单路 CMPSS 内部 DAC 的跳闸阈值电压。
 * @note   换算：code = V / 3.3 × 4096，四舍五入；参考电压固定按 3.3 V 算，
 *         如果板上 VDDA 实际不是 3.3 V，这里要跟着改，否则阈值整体偏移。
 * @note   写入的是 SYSCLK 同步的 DAC 影子值，下一个 SYSCLK 周期就生效，不需要额外触发。
 * @param  CMPSS_Base         CMPSS 模块基地址。
 * @param  DAC_Channel        阈值通道：COMPER_DAC_HIGH（高比较器）/ COMPER_DAC_LOW。
 * @param  ThresholdVoltage   阈值电压，单位 V，超界会被钳到 [0, 3.3]。
 * @return 无。
 */
void Comper_SetDACVoltage(uint32_t CMPSS_Base, Comper_DACChannel DAC_Channel,
                          float32_t ThresholdVoltage)
{
    const float32_t RefVoltage = 3.3f;

    if (ThresholdVoltage > RefVoltage)
    {
        ThresholdVoltage = RefVoltage;
    }
    if (ThresholdVoltage < 0.0f)
    {
        ThresholdVoltage = 0.0f;
    }

    uint16_t DacCode = (uint16_t)(ThresholdVoltage / RefVoltage * 4096.0f + 0.5f);

    if (DAC_Channel == COMPER_DAC_HIGH)
    {
        CMPSS_setDACValueHigh(CMPSS_Base, DacCode);
    }
    else
    {
        CMPSS_setDACValueLow(CMPSS_Base, DacCode);
    }
}

/**
 * @brief  清除单路的比较器滤波锁存与 ePWM 侧全部 TripZone 标志。
 * @note   顺序不能反：先清上游 CMPSS 的 FILTERLATCH，再清下游 ePWM 的 TZFLG；
 *         反过来的话，CMPSS 里仍在的锁存会在下一拍又把 TZ 标志置起来。
 * @note   一次清 OST / CBC / DCAEVT1 / DCBEVT1 / DCAEVT2 / DCBEVT2 与 TZ 中断标志 ——
 *         漏清哪个，之后一使能 PIE 就是中断风暴。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @param  EPWM_Base   对应的 ePWM 模块基地址。
 * @return 无。
 */
void Comper_ClearTripFlags(uint32_t CMPSS_Base, uint32_t EPWM_Base)
{
    /* 先清上游 CMPSS 侧滤波锁存 */
    CMPSS_clearFilterLatchHigh(CMPSS_Base);
    CMPSS_clearFilterLatchLow(CMPSS_Base);

    /* 再清下游 ePWM TZ 侧所有标志 */
    EPWM_clearTripZoneFlag(EPWM_Base,
        EPWM_TZ_FLAG_OST       |
        EPWM_TZ_FLAG_CBC       |
        EPWM_TZ_FLAG_DCAEVT1   |
        EPWM_TZ_FLAG_DCBEVT1   |
        EPWM_TZ_FLAG_DCAEVT2   |
        EPWM_TZ_FLAG_DCBEVT2   |
        EPWM_TZ_INTERRUPT);
}

/**
 * @brief  手动锁定 OSHT：软件强制 one-shot 跳闸，锁存停机。
 * @note   用于调试"封波是否真的生效"，也可作为软件保护的最后一道开关。
 *         写的是 TZFRC.OST，受 EALLOW 保护，内部已包好 EALLOW/EDIS。
 * @note   OSHT 是锁存型：跳闸后必须调 Comper_ClearTripFlags() 才能恢复，
 *         且不会自己随周期复位（这一点和 CBC 相反）。
 * @param  CMPSS_Base  CMPSS 模块基地址（用它查表定位配对的 ePWM）。
 * @return 无。
 */
void Comper_ForceOSTTrip(uint32_t CMPSS_Base)
{
    uint16_t idx = Comper_FindIndex(CMPSS_Base);

    if (idx >= COMPER_MAX_CH) { return; }
    if (s_pwmBase[idx] == 0U) { return; }

    /* 写 TZFRC.OST 位，软件强制 one-shot 跳闸锁存
     * TZFRC 受 EALLOW 保护，必须先解锁再写 */
    EALLOW;
    HWREGH(s_pwmBase[idx] + EPWM_O_TZFRC) |= EPWM_TZFRC_OST;
    EDIS;
}


/**
 * @brief  周期性检查所有通道的 CBC 跳闸，按上升沿计数，超阈值自动升级为 OSHT 停机。
 * @note   只看 CBC 标志的 0→1 边沿，所以调用频率决定计数精度：主循环里每圈一次即可，
 *         但不要放进"可能被阻塞很久"的路径里，否则一次跳闸可能整段被漏掉。
 * @note   达到 s_cbcTripThreshold[i] 时软件补一发 TZFRC.OST 锁存停机 ——
 *         这是"反复过流"到"彻底停机"的升级策略，阈值填 0 表示只计数不停机。
 * @return 无。
 */
void Comper_CheckCBCTrip(void)
{
    uint16_t i;
    uint16_t curFlag;

    for (i = 0U; i < COMPER_MAX_CH; i++)
    {
        if (s_cmpssBase[i] == 0U || s_pwmBase[i] == 0U)
        {
            continue;
        }

        /* 读取当前 CBC 标志位状态 */
        curFlag = (uint16_t)EPWM_getTripZoneFlagStatus(s_pwmBase[i]) & EPWM_TZ_FLAG_CBC;

        /* 上升沿检测：上一次为0，本次为1 → 新的一次跳闸 */
        if ((s_cbcLastFlag[i] == 0U) && (curFlag != 0U))
        {
            s_cbcCount[i]++;

            /* 达到阈值且阈值非0 → 软件触发 OSHT 锁存停机 */
            if ((s_cbcTripThreshold[i] > 0U) && (s_cbcCount[i] >= s_cbcTripThreshold[i]))
            {
               /* 写 TZFRC.OST 位，软件强制 one-shot 跳闸锁存
               * TZFRC 受 EALLOW 保护，必须先解锁再写 */
               EALLOW;
               HWREGH(s_pwmBase[i] + EPWM_O_TZFRC) |= EPWM_TZFRC_OST;
               EDIS;
            }
        }
        /* 保存本次状态，用于下一次边沿判断 */
        s_cbcLastFlag[i] = curFlag;
    }
}

/**
 * @brief  读指定通道累计的 CBC 跳闸次数。
 * @note   计数由 Comper_CheckCBCTrip() 维护，只有边沿才 +1；
 *         上电后不清零的话会一直累加，需要时用 Comper_ResetCBCCount() 手动清。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @return 累计跳闸次数；基址未收录时返回 0。
 */
uint32_t Comper_GetCBCCount(uint32_t CMPSS_Base)
{
    uint16_t idx = Comper_FindIndex(CMPSS_Base);
    if (idx >= COMPER_MAX_CH) { return 0U; }
    return s_cbcCount[idx];
}

/**
 * @brief  清零指定通道的 CBC 跳闸计数。
 * @note   同时把 s_cbcLastFlag 清 0，否则当前若正处于 CBC 有效电平，
 *         下一次边沿检测会被这次"未清的旧值"直接吞掉。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @return 无。
 */
void Comper_ResetCBCCount(uint32_t CMPSS_Base)
{
    uint16_t idx = Comper_FindIndex(CMPSS_Base);
    if (idx >= COMPER_MAX_CH) { return; }
    s_cbcCount[idx] = 0U;
    s_cbcLastFlag[idx] = 0U;
}

/**
 * @brief  设置 CBC 超限自动停机阈值。
 * @note   阈值是"累计次数"，不是"连续次数"：达到即软件补 OSHT，之后要清标志才能继续跑。
 *         填 0 表示关闭自动停机（仍会计数，便于观测）。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @param  Threshold   跳闸次数阈值，0 = 禁用自动停机。
 * @return 无。
 */
void Comper_SetCBCOverLimit(uint32_t CMPSS_Base, uint32_t Threshold)
{
    uint16_t idx = Comper_FindIndex(CMPSS_Base);
    if (idx >= COMPER_MAX_CH) { return; }
    s_cbcTripThreshold[idx] = Threshold;
}
