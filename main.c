#include "driverlib.h"
#include "device.h"
#include "board.h"
#include "MySCI.h"
#include "Key.h"
#include "MyADC.h"
#include "MyDAC.h"
#include "OLED.h"
//定时器1,2不需要软件清零，由硬件自动置位其标志位为TIF
uint16_t adc_1[6],adc_2[6],adc_3[6];
float32_t adc1,adc2,adc3,adc4,adc5,adc6;
//如果在中断修改类似于这种全局变量一定要加volatile，且变量最好要初始化
volatile uint32_t Key_Num=1;
void main(void)
{
   /*固定初始化 */
   Device_init(); //系统初始化
   uint32_t g_sysclk = SysCtl_getClock(DEVICE_OSCSRC_FREQ);
   Interrupt_initModule(); //清除所有中断
   Interrupt_initVectorTable();    //中断向量表声明
   DC_DC_init();//不可随意更改位置,要最先初始化
   SysCtl_disablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);//不用sysconfig配置用这两个函数也可以启动相位对齐！！！推荐使用这种方式！！！
   Board_init(); //外设初始化
   SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);
   Key_Init();
   OLED_Init();
// MySCI_Init(&SCI0,(void *)SCI0_BASE);
   EPWM_setCounterCompareValue(PWM1_BASE,EPWM_COUNTER_COMPARE_A,PWM1_CMPA);
   EPWM_setCounterCompareValue(PWM1_BASE,EPWM_COUNTER_COMPARE_B,PWM1_CMPB);

   EPWM_setCounterCompareValue(PWM2_BASE,EPWM_COUNTER_COMPARE_A,PWM2_CMPA);
   EPWM_setCounterCompareValue(PWM2_BASE,EPWM_COUNTER_COMPARE_B,PWM2_CMPB);

   EPWM_setCounterCompareValue(PWM3_BASE,EPWM_COUNTER_COMPARE_A,PWM3_CMPA);
   EPWM_setCounterCompareValue(PWM3_BASE,EPWM_COUNTER_COMPARE_B,PWM3_CMPB);
   CPUTimer_startTimer(CPUTIMER0_BASE);//打开定时器中断
   Interrupt_enableGlobal();//启动CPU总中断
   OLED_Printf(0, 0, OLED_8X16, "love me");
   OLED_Update();
   MyDAC_SetValue(DAC1_BASE,1500);
   MyDAC_SetValue(DAC2_BASE,2500);
    while(1)
    { 
        Key_Num=Key_Check(3,Key_Single);
        if(Key_Num == 1)
        {
         GPIO_togglePin(LED1);
        }
    }
}

/*本节讲的主要是将函数放到RAM区加速函数的运行时*/
/*模板如下
#pragma CODE_SECTION(test_fun,"TI.ramfuns");
void test_fun()
{



}
*/

//PWM中断模板
// __interrupt void INT_PWM1_ISR(void)
// {
//    //  GPIO_togglePin(LED1);
//    EPWM_clearEventTriggerInterruptFlag(PWM1_BASE);
//    Interrupt_clearACKGroup(INT_PWM1_INTERRUPT_ACK_GROUP);
// }

__interrupt void INT_ADC0_1_ISR(void)
{

   MyADC_ReadAllSoc(ADC_Rank_0, adc_1);
   MyADC_ReadAllSoc(ADC_Rank_1, adc_2);
   MyADC_ReadAllSoc(ADC_Rank_2, adc_3);
   ADC_clearInterruptStatus(ADC0_BASE, ADC_INT_NUMBER1);
   Interrupt_clearACKGroup(INT_ADC0_1_INTERRUPT_ACK_GROUP);
}
