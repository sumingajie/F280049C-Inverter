#include "driverlib.h"
#include "device.h"
#include "board.h"
#include "MySCI.h"

uint8_t TX_Data[16]={0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa};
//定时器0必须得软件清零，其进入中断的触发信号未接入TIF模块故而只能够软件清除
__interrupt void INT_Timer0_ISR(void)
{
   GPIO_togglePin(LED1);
   // GPIO_togglePin(LED2);
   Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);//清除标志位
}
//定时器1,2不需要软件清零，由硬件自动置位其标志位为TIF


//如果在中断修改类似于这种全局变量一定要加volatile，且变量最好要初始化
volatile uint32_t Key_Num=1;
float a=1.5f,b=2.0f,c=3.0f;
void main(void)
{
   /*固定初始化 */
   Device_init(); //系统初始化
   Interrupt_initModule(); //清除所有中断
   Interrupt_initVectorTable();    //中断向量表声明
   Board_init(); //外设初始化

   MySCI_Init(&SCI0,(void *)SCI0_BASE);
  // CPUTimer_startTimer(CPUTIMER0_BASE);//打开定时器
   SCI0.Write(&SCI0,TX_Data,10);
   Interrupt_enableGlobal();//启动CPU总中断
    while(1)
    {
      MySCI_Check_Error(&SCI0);

      //   Key_Num=GPIO_readPin(Key1);
      //   if(Key_Num == 0)
      //   {
      //       DEVICE_DELAY_US(20e3);
      //       if(Key_Num == 0)
      //       {
      //       GPIO_writePin(LED1,1);
      //       GPIO_writePin(LED2,1);
      //       }
      //   }
      //   else
      //   {
      //       GPIO_writePin(LED1,0);
      //       GPIO_writePin(LED2,0);
      //   }


      GPIO_togglePin(LED1);

      GPIO_togglePin(LED2);
      DEVICE_DELAY_US(200e3);
    }
}

