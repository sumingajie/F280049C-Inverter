#include "MySCI.h"
uint16_t SCI_Error_State=(SCI_RXSTATUS_PARITY | SCI_RXSTATUS_OVERRUN | SCI_RXSTATUS_FRAMING | SCI_RXSTATUS_ERROR);
uint16_t SCI_Error=0;
MySCI SCI0;

/*=============================================通用写接口===================================*/
/**
 * @brief  连续发送多字节数据（统一阻塞发送）
 */
 void SCI_WriteMulti(MySCI *self, uint8_t *Data, uint16_t Count)
 {
      SCI_writeCharArray((uint32_t)self->handle,(const uint16_t *)Data,Count);//会自动判断是否开启FIFO
 }
 /*=============================================通用读接口===================================*/
 /**
  * @brief  读取接收缓冲区数据
  */
 void SCI_ReadMulti(MySCI *self, uint16_t Count)
 {     
   uint16_t i;
   for(i=0 ; i<Count ;i++)
   {
     self->rx_buf[i]=SCI_readCharNonBlocking((uint32_t)self->handle);
   }
 }

/*=============================================初始化===================================*/
/**
 * @brief  SCI对象初始化
 */

 void MySCI_Init(MySCI *self, void *handle)
 {
     self->handle  = handle;
     memset((void *)self->rx_buf, 0, MYSCI_RX_BUF_LEN);
     /* 中断模式：启动第一次单字节接收 */
     SCI_enableInterrupt((uint32_t)self->handle, SCI_INT_RXRDY_BRKDT);   // 开启SCI接收中断
     /* 绑定读写函数指针 */
     self->Write = SCI_WriteMulti;
     self->Read  = SCI_ReadMulti;
}

void MySCI_Check_Error(MySCI *self)
{
        //检查SCI寄存器进而判断是否出现错误复位寄存器可清除错误
        SCI_Error = SCI_getRxStatus((uint32_t)self->handle);
        if((SCI_Error & SCI_Error_State) > 0)
        {
        SCI_performSoftwareReset((uint32_t)self->handle);
        }
}

__interrupt void INT_SCI0_RX_ISR(void)
{
   SCI_ReadMulti(&SCI0,10);
   if(SCI0.rx_buf[1]==0x55)
   {
      GPIO_togglePin(LED2);
   }
   #if (MYUART_MODE_SEL == MYSCI_MODE_HW_FIFO)
   SCI_clearInterruptStatus(SCIA_BASE,SCI_INT_RXFF);//清除到达阈值时所发的标志位，该标志位不会硬件自动消除必须手动清零
   #endif
   Interrupt_clearACKGroup(INT_SCI0_RX_INTERRUPT_ACK_GROUP);//清除标志位
}

