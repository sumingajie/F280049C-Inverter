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

/* ============================================================
 *  内部辅助：通过基地址查找通道索引
 * ============================================================ */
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

/* ============================================================
 *  初始化单路：清除所有残留锁存与标志
 * ============================================================ */
void Comper_Inits(uint32_t CMPSS_Base, uint32_t EPWM_Base)
{
    Comper_ClearTripFlags(CMPSS_Base, EPWM_Base);
}

/* ============================================================
 *  批量初始化所有有效通道
 *  统一执行一次上电延时，自动跳过基地址为 0 的未启用通道
 * ============================================================ */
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

/* ============================================================
 *  设置 DAC 阈值电压（SYSCLK 装载等效立即生效，参考固定 3.3V）
 * ============================================================ */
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

/* ============================================================
 *  清除单路跳闸标志 + 比较器滤波锁存
 * ============================================================ */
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

/* ============================================================
*  手动锁定 OSHT（软件强制 one-shot 跳闸，锁存停机）
*  通过 CMPSS 基地址查表定位对应 ePWM，未启用通道直接返回
* ============================================================ */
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


/* ============================================================
 *  周期性检查所有有效通道 CBC 跳闸，边沿检测计数
 *  达到阈值自动升级为 OSHT 锁存停机
 * ============================================================ */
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

/* ============================================================
 *  获取指定通道 CBC 累计跳闸次数
 * ============================================================ */
uint32_t Comper_GetCBCCount(uint32_t CMPSS_Base)
{
    uint16_t idx = Comper_FindIndex(CMPSS_Base);
    if (idx >= COMPER_MAX_CH) { return 0U; }
    return s_cbcCount[idx];
}

/* ============================================================
 *  清零指定通道 CBC 跳闸计数
 * ============================================================ */
void Comper_ResetCBCCount(uint32_t CMPSS_Base)
{
    uint16_t idx = Comper_FindIndex(CMPSS_Base);
    if (idx >= COMPER_MAX_CH) { return; }
    s_cbcCount[idx] = 0U;
    s_cbcLastFlag[idx] = 0U;
}

/* ============================================================
 *  设置 CBC 超限自动停机阈值
 * ============================================================ */
void Comper_SetCBCOverLimit(uint32_t CMPSS_Base, uint32_t Threshold)
{
    uint16_t idx = Comper_FindIndex(CMPSS_Base);
    if (idx >= COMPER_MAX_CH) { return; }
    s_cbcTripThreshold[idx] = Threshold;
}
