#include "Comper.h"
#include "device.h"
#include <math.h>

/* ============================================================
 *  初始化单路：清除所有残留锁存与标志
 * ============================================================ */
void Comper_Inits(uint32_t CMPSS_Base, uint32_t EPWM_Base)
{
    Comper_ClearTripFlags(CMPSS_Base, EPWM_Base);
}

/* ============================================================
 *  批量初始化所有通道：统一上电延时 + 循环装配
 * ============================================================ */
void Comper_Init(void)
{
    /* 全局只等一次：DAC 和比较器上电稳定，避免尖峰误触发 */
    DEVICE_DELAY_US(500U);
    Comper_Inits(COMP1_BASE, PWM1_BASE);
    Comper_Inits(COMP2_BASE, PWM1_BASE);
}

/* ============================================================
 *  设置 DAC 阈值电压（SYSCLK 装载模式下等效立即生效，参考固定 3.3V）
 * ============================================================ */
 void Comper_SetDACVoltage(uint32_t CMPSS_Base, Comper_DACChannel DAC_Channel,float32_t ThresholdVoltage)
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
      // 标准 DriverLib API：写影子寄存器
      // SysConfig 配置为 SYSCLK 装载时，写入后立即同步到活动寄存器，等效立即生效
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
