#include "RMS.h"
#include <stddef.h>

/* 非整数倍时，最多向后凑多少个基波周期来满足"整周期" */
#define RMS_PERIODS_MAX   16U
/* 判定 fsw/fsig 是否已经接近整数 */
#define RMS_LEN_TOL       1e-3f

/**
 * @brief  清空累加窗口，RMS 输出归零。
 * @note   用 memset 式的整字段清零，避免像旧版那样漏掉某个累加量
 *         （旧版 Init 就漏了 sum_x，重新初始化后 sum_x 残留导致开方出 NaN）。
 * @param  RMS_s 当前RMS算法实例。
 * @return 无。
 */
void RMS_Block_Auto_Reset(RMS_Block_Auto_t *RMS_s)
{
    if (RMS_s == NULL)
    {
        return;
    }

    RMS_s->sum_sq     = 0ULL;
    RMS_s->sum_x      = 0ULL;
    RMS_s->cnt        = 0U;
    RMS_s->ready      = RMS_ST_IDLE;
    RMS_s->rms_adc_ac = 0.0f;
}

/**
 * @brief  自动整周期块RMS初始化。
 * @note   传入开关频率、基波频率自动计算采样窗口点数。
 *         单个周期不是整数个点时，旧版直接 ceil() 得到的是 1.002 个周期，并不"整"；
 *         这里改为向后找最小的 k，使 k 个周期正好是整数个点，窗口取 round(k*N)。
 *         例：fsw=10k/fsig=50 -> N=200 整数，窗口 200 点 = 1 个周期（本工程即此情况）；
 *             fsw=10k/fsig=60 -> N=166.67，k=3 时 500 点 = 3 个整周期。
 * @param  RMS_s 当前RMS算法实例。
 * @param  fsw   开关/控制中断频率，单位Hz（= UpdateISR 的调用频率）。
 * @param  fsig  被测正弦基波频率，单位Hz。
 * @return 无。
 */
void RMS_Block_Auto_Init(RMS_Block_Auto_t *RMS_s, float fsw, float fsig)
{
    float    f_len  = 1.0f;   /* 兜底值，任何情况下窗口长度都不允许为 0 */
    uint16_t is_int = 0U;

    if (RMS_s == NULL)
    {
        return;
    }

    if ((fsw > 0.0f) && (fsig > 0.0f))
    {
        float N = fsw / fsig;                       /* 一个基波周期内的采样点数 */

        if (fabsf(N - roundf(N)) < RMS_LEN_TOL)
        {
            f_len  = roundf(N);                     /* 本来就是整数个点，1 个周期即整周期 */
            is_int = 1U;
        }
        else
        {
            uint16_t k;

            for (k = 1U; k <= RMS_PERIODS_MAX; k++)
            {
                float M = N * (float)k;

                if (fabsf(M - roundf(M)) < RMS_LEN_TOL)
                {
                    f_len = roundf(M);              /* k 个周期正好凑成整数个点 */
                    break;
                }
            }

            if (k > RMS_PERIODS_MAX)
            {
                f_len = ceilf(N);                   /* 凑不出来，退回向上取整 */
            }
        }
    }

    /* 钳到 uint16 合法范围：挡住 fsw<fsig（f_len<1）、除零/极值造成的溢出，
       避免 block_len=0 之后每拍 ready 都置位、后台还拿 0 当除数 */
    if (!(f_len >= 1.0f))       { f_len = 1.0f; }
    if (f_len > 65535.0f)       { f_len = 65535.0f; }

    RMS_s->block_len  = (uint16_t)f_len;
    RMS_s->is_integer = is_int;

    RMS_Block_Auto_Reset(RMS_s);
}

/**
 * @brief  自动整周期块RMS中断内单点更新。
 * @note   每个控制周期调用一次，输入原始ADC整数采样值；仅执行整数乘加，无浮点运算。
 *         窗口满后（ready=1）直接丢弃采样，不再累加：这样 cnt 恒等于 block_len，
 *         窗口永远保持整数个基波周期，后台即使被 OLED/延时卡住也不会
 *         出现 cnt 超长（旧版会一直加到 uint16 回绕）或拿错除数的问题。
 * @param  RMS_s 当前RMS算法实例。
 * @param  adc_val 当前ADC原始采样值。
 * @return 无。
 */
void RMS_Block_Auto_UpdateISR(RMS_Block_Auto_t *RMS_s, uint16_t adc_val)
{
    uint16_t st;

    if (RMS_s == NULL)
    {
        return;
    }

    st = RMS_s->ready;              /* 只读一次，不让 volatile 被重复访问 */

    if (st == RMS_ST_READY)
    {
        return;                     /* 窗口已满，等后台取走，本拍采样丢弃 */
    }

    if (st == RMS_ST_CONSUMED)
    {
        /* 后台已取走上一窗快照，由中断自己开新窗。
           清零发生在中断上下文，与后台的读取天然不交错，不需要关中断。 */
        RMS_s->sum_sq = 0ULL;
        RMS_s->sum_x  = 0ULL;
        RMS_s->cnt    = 0U;
        RMS_s->ready  = RMS_ST_IDLE;
    }

    RMS_s->sum_sq += (uint64_t)adc_val * (uint64_t)adc_val;
    RMS_s->sum_x  += (uint64_t)adc_val;
    RMS_s->cnt++;

    if (RMS_s->cnt >= RMS_s->block_len)
    {
        RMS_s->ready = RMS_ST_READY;
    }
}

/**
 * @brief  自动整周期块RMS后台浮点计算。
 * @note   在主循环调用，ready=1 时取走快照。
 *         取完先置 ready=2 再算，中断看到 2 才会清累加量，因此本函数内的读取
 *         不会和中断的累加交错（单生产者/单消费者，无需临界区）。
 * @param  RMS_s 当前RMS算法实例。
 * @return 无。
 */
void RMS_Block_Auto_CalcBack(RMS_Block_Auto_t *RMS_s)
{
    uint64_t sum_sq;
    uint64_t sum_x;
    uint64_t num;
    uint16_t n;

    if (RMS_s == NULL)
    {
        return;
    }

    if (RMS_s->ready != RMS_ST_READY)
    {
        return;
    }

    /* 1. 取快照。此刻 ready==1，中断只会 return，不会改写这三个量 */
    sum_sq = RMS_s->sum_sq;
    sum_x  = RMS_s->sum_x;
    n      = RMS_s->cnt;

    /* 2. 交还控制权，通知中断下一拍开新窗 */
    RMS_s->ready = RMS_ST_CONSUMED;

    if (n == 0U)
    {
        RMS_s->rms_adc_ac = 0.0f;
        return;
    }

    /* 3. n*Σx² - (Σx)² = n * Σ(x-mean)² ，纯整数运算：
          旧版用 float 先算 mean 再相减，两个 1e9 量级的数相减只剩几十~几百的方差，
          被 float 的 ulp 吃掉，空载时误差可达 28%，甚至减成负数让 sqrtf 出 NaN。
          这里上界 7.2e16（block_len=65535 时）远小于 1.8e19，不会溢出，且恒 >= 0。 */
    num = (uint64_t)n * sum_sq - sum_x * sum_x;

    /* 4. rms = sqrt(num / n²) = sqrt(num) / n ，只在最后落一次 float */
    RMS_s->rms_adc_ac = sqrtf((float)num) / (float)n;
}
