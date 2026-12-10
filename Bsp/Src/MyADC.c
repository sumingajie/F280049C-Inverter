/*
 * ADC 驱动实现（Bsp 层）：软件触发、批量读 SOC 结果、阻塞等 EOC。
 *
 * 数据流：ADC 由 ePWM 的 SOC 触发（SysConfig 配好），转换完成后 INT1 进
 *         INT_ADC0_1_ISR()，在 ISR 里把三个 ADC 的 SOC0~SOC5 一次性搬到
 *         adc_1 / adc_2 / adc_3 三组缓冲，主循环和算法层只读这三组数组。
 *
 * ⚠ 三条必须记住的约定：
 *   1. 三个 ADC 的 INT1 都开了，但 PIE 里只使能 ADC0 的；
 *      另外两路的 INT1 标志若不清会一直常亮，日后一使能 PIE 就是中断风暴 ——
 *      所以 ISR 第一步把三路标志全部清掉。
 *   2. 先清标志、后读结果：反过来的话转换一旦比读取更快，新数据会覆盖
 *      正在搬的那一组。
 *   3. MyADC_WaitEOC() 是死等（没有超时），只能用在初始化的自检流程里，
 *      不要放进主循环 —— ADC 没配好时会把整机卡死。
 */

#include "MyADC.h"

/**
 * @brief 触发指定ADC模块的指定SOC通道转换
 * @param ADC_Rank  : ADC模块选择掩码，ADC_Rank_0 / ADC_Rank_1 / ADC_Rank_2，支持位或多选
 * @param ADC_Channel : SOC通道掩码，支持位或多选
 * @return 无。
 */
void MyADC_Start(ADC_Rank_t ADC_Rank, ADC_Channel_t ADC_Channel)
{
    if(ADC_Rank & ADC_Rank_0)
    {
        ADC_forceMultipleSOC(ADC0_BASE, ADC_Channel);
    }
    if(ADC_Rank & ADC_Rank_1)
    {
        ADC_forceMultipleSOC(ADC1_BASE, ADC_Channel);
    }
    if(ADC_Rank & ADC_Rank_2)
    {
        ADC_forceMultipleSOC(ADC2_BASE, ADC_Channel);
    }
}

/**
 * @brief 批量读取指定ADC模块SOC0~SOC5共6路采样结果到缓存数组
 * @param ADC_Rank  : ADC模块选择掩码，仅支持单选 ADC_Rank_0 / ADC_Rank_1 / ADC_Rank_2
 * @param pBuf      : 结果缓存指针，数组长度必须≥6
 * @return 无。
 * @note  pBuf[0]对应SOC0，pBuf[1]对应SOC1 ... pBuf[5]对应SOC5
 */
void MyADC_ReadAllSoc(ADC_Rank_t ADC_Rank, uint16_t *pBuf)
{
    uint32_t resultBase;
    if(pBuf == NULL) return;
    switch(ADC_Rank)
    {
        case ADC_Rank_0: resultBase = ADCARESULT_BASE; break;
        case ADC_Rank_1: resultBase = ADCBRESULT_BASE; break;
        case ADC_Rank_2: resultBase = ADCCRESULT_BASE; break;
        default: return;
    }
    pBuf[0] = ADC_readResult(resultBase, ADC_SOC_NUMBER0);
    pBuf[1] = ADC_readResult(resultBase, ADC_SOC_NUMBER1);
    pBuf[2] = ADC_readResult(resultBase, ADC_SOC_NUMBER2);
    pBuf[3] = ADC_readResult(resultBase, ADC_SOC_NUMBER3);
    pBuf[4] = ADC_readResult(resultBase, ADC_SOC_NUMBER4);
    pBuf[5] = ADC_readResult(resultBase, ADC_SOC_NUMBER5);
}

/**
 * @brief 阻塞等待指定ADC模块INT1转换完成，并自动清除INT1中断标志
 * @param ADC_Rank  : ADC模块选择掩码，支持位或多选
 * @return 无。
 * @note  该函数为阻塞等待，依赖ADC_INT_NUMBER1作为转换结束标志
 */
void MyADC_WaitEOC(ADC_Rank_t ADC_Rank)
{
    if(ADC_Rank & ADC_Rank_0)
    {
        while( ADC_getInterruptStatus(ADC0_BASE, ADC_INT_NUMBER1) == false ){}
        ADC_clearInterruptStatus(ADC0_BASE, ADC_INT_NUMBER1);
    }
    if(ADC_Rank & ADC_Rank_1)
    {
        while( ADC_getInterruptStatus(ADC1_BASE, ADC_INT_NUMBER1) == false ){}
        ADC_clearInterruptStatus(ADC1_BASE, ADC_INT_NUMBER1);
    }
    if(ADC_Rank & ADC_Rank_2)
    {
        while( ADC_getInterruptStatus(ADC2_BASE, ADC_INT_NUMBER1) == false ){}
        ADC_clearInterruptStatus(ADC2_BASE, ADC_INT_NUMBER1);
    }
}

/**
 * @brief ADC软件触发全流程测试函数
 * @note  测试流程：软件触发全部ADC、全部SOC转换 -> 阻塞等待INT1 EOC完成 ->
 *        批量读取ADC0/ADC1/ADC2的SOC0~SOC5结果，存入三组缓存
 * @param adc1Buf : ADC0(ADCA)结果缓存，长度≥6，[0]~[5]对应SOC0~SOC5
 * @param adc2Buf : ADC1(ADCB)结果缓存，长度≥6，[0]~[5]对应SOC0~SOC5
 * @param adc3Buf : ADC2(ADCC)结果缓存，长度≥6，[0]~[5]对应SOC0~SOC5
 * @return 无。
 */
 void MyADC_TestTriggerAll(uint16_t *adc1Buf, uint16_t *adc2Buf, uint16_t *adc3Buf)
 {
     // 空指针保护
     if((adc1Buf == NULL) || (adc2Buf == NULL) || (adc3Buf == NULL))
     {
         return;
     }
 
     // 软件触发：全部ADC，全部SOC通道
     MyADC_Start(ADC_Rank_ALL, ADC_CHANNEL_ALL);
     // 阻塞等待所有ADC转换结束，自动清INT1标志位
     MyADC_WaitEOC(ADC_Rank_ALL);
 
     // 批量读取ADC0、ADC1、ADC2的SOC0~SOC5
     MyADC_ReadAllSoc(ADC_Rank_0, adc1Buf);
     MyADC_ReadAllSoc(ADC_Rank_1, adc2Buf);
     MyADC_ReadAllSoc(ADC_Rank_2, adc3Buf);
 }


 uint16_t adc_1[6],adc_2[6],adc_3[6];

/**
 * @brief  ADC0 的 INT1 中断：清标志 → 应答 PIE → 搬三个 ADC 的 SOC0~SOC5。
 * @note   第 1 步就把三路 INT1 标志和 PIE 应答都清掉，避免"读结果期间又来中断"
 *         导致的丢帧/覆盖；这也是为什么 ISR 里读数据是安全的主因。
 * @note   用 LED1 翻转做"进过中断"的肉眼确认，正式产品里可以去掉。
 * @return 无。
 */
__interrupt void INT_ADC0_1_ISR(void)
{
    // 第1步：立刻清中断标志 + PIE应答，彻底避免丢中断
    // 三个ADC的INT1都开了，只有ADC0的PIE被使能；ADC1/ADC2的INT1标志
    // 若不清，会一直常亮（一旦以后在PIE里使能它们就会变成中断风暴）。
    ADC_clearInterruptStatus(ADC0_BASE, ADC_INT_NUMBER1);
    ADC_clearInterruptStatus(ADC1_BASE, ADC_INT_NUMBER1);
    ADC_clearInterruptStatus(ADC2_BASE, ADC_INT_NUMBER1);
    
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
    GPIO_togglePin(LED1);
    // 第2步：再读取采样结果、更新DAC
    MyADC_ReadAllSoc(ADC_Rank_0, adc_1);
    MyADC_ReadAllSoc(ADC_Rank_1, adc_2);
    MyADC_ReadAllSoc(ADC_Rank_2, adc_3);
    
   //  MyDAC_SetValue(DAC1_BASE, adc_1[0]);
   //  MyDAC_SetValue(DAC2_BASE, adc_1[1]);
}
