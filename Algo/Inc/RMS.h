/*
 * 自动整周期块 RMS（Algo 层）：把"中断里累加、后台里开方"拆开，测量交流有效值。
 *
 * 定位：纯算法，零硬件依赖；输入是一串 uint16 的 ADC 原始值，输出是**已扣直流**的
 *       交流有效值（仍在 ADC 域，换算成安培/伏特由 App 层用标定宏完成）。
 * 为什么这么设计：中断里只做整数乘加（几十个周期），开方与除法全部丢给主循环，
 *       保证 20 kHz 控制环里不会因为 sqrtf 抖动。
 *
 * ⚠ 三条必须记住的约定：
 *   1. 窗口长度由 fsw / fsig 自动算，且必须是**整数个基波周期**，
 *      否则有效值会随相位漂移（旧版 ceil() 的做法就有这个问题）。
 *   2. UpdateISR() 每拍恰好一次；CalcBack() 只在主循环调，两者通过 ready 握手，
 *      不需要关中断。
 *   3. 三个累加量与 ready 都是 volatile，声明时别把 volatile 漏掉。
 */

#ifndef __RMS_H
#define __RMS_H

#include <stdint.h>
#include <math.h>

/**
 * @brief 自动整周期块RMS结构体
 * @note  中断内仅整数累加，浮点开方放到后台执行；输出ADC域RMS，电压换算由外部完成。
 *
 * @note  sum_sq / sum_x / cnt / ready 由控制中断写、主循环读，**必须是 volatile**，
 *        否则编译器有权把主循环里的 ready 判断提到循环外（C 标准视其为未定义行为）。
 *
 * @note  ready 是中断与后台之间的握手状态，不要再当普通布尔量赋值：
 *        0 = idle     正在累加，窗口未满
 *        1 = ready    窗口已满，等待后台 CalcBack 取走
 *        2 = consumed 后台已取走快照，等下一次中断进来时由中断自己开新窗
 *        用"后台置2、中断清零"的方式代替关中断临界区，
 *        这样 Algo 层不需要 include driverlib，也不会因为主循环被 OLED/延时阻塞而丢数据。
 */
typedef struct
{
    volatile uint64_t sum_sq;     // 窗口内 ADC 采样值平方的累加和
    volatile uint64_t sum_x;      // 窗口内 ADC 采样值的累加和（用来求直流均值）
    volatile uint16_t cnt;        // 窗口内已累加的点数
    uint16_t          block_len;  // 窗口长度（点数），Init 算好后运行期不变
    volatile uint16_t ready;      // 握手状态，见上
    uint16_t          is_integer; // 1 = fsw/fsig 本身是整数，窗口正好 1 个基波周期
    float             rms_adc_ac; // 扣除直流后的交流ADC域RMS
} RMS_Block_Auto_t;

/* ready 字段的三个状态值 */
#define RMS_ST_IDLE       0U
#define RMS_ST_READY      1U
#define RMS_ST_CONSUMED   2U

/**
 * @brief 初始化，传入开关频率、基波频率自动计算窗口点数
 * @param RMS_s 当前RMS算法实例。
 * @param fsw   开关/控制中断频率 Hz（即 UpdateISR 的调用频率）。
 * @param fsig  被测正弦基波频率 Hz。
 * @return 无。
 * @note  内部会把所有累加量清零，重复调用是安全的。
 */
void RMS_Block_Auto_Init(RMS_Block_Auto_t *RMS_s, float fsw, float fsig);

/**
 * @brief 清空累加窗口，RMS 输出归零。
 * @param RMS_s 当前RMS算法实例。
 * @return 无。
 * @note  只能在中断不会调用 UpdateISR 的时刻调用：Init 内部、或 g_runFlag 由 0 置 1
 *        **之前**。若在中断正在累加时调用，可能残留一个采样点，导致随后一个窗口偏小。
 */
void RMS_Block_Auto_Reset(RMS_Block_Auto_t *RMS_s);

/**
 * @brief 中断内调用，输入原始ADC uint16采样值
 * @param RMS_s 当前RMS算法实例。
 * @param adc_val 当前ADC原始采样值。
 * @return 无。
 * @note  每拍必须调且只能调一次。窗口满后（ready=1）会主动丢弃采样，不再累加，
 *        保证窗口长度恒等于 block_len（= 整数个基波周期）。
 */
void RMS_Block_Auto_UpdateISR(RMS_Block_Auto_t *RMS_s, uint16_t adc_val);

/**
 * @brief 后台主循环调用，ready标志置1时执行浮点运算
 * @param RMS_s 当前RMS算法实例。
 * @return 无。
 * @note  只在主循环（中断已使能）里调用。计算量在后台完成，不占中断时间。
 */
void RMS_Block_Auto_CalcBack(RMS_Block_Auto_t *RMS_s);

#endif
