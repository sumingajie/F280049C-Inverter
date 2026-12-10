/*
 * SCI 串口驱动实现（Bsp 层）：阻塞发送 + 中断/轮询接收。
 *
 * 设计取舍：发送走 SCI_writeCharArray()（库内部会判断 FIFO 开没开），
 * 一把梭把整串塞进去、阻塞到发完 —— 数据量小、调用频率低，简单可靠；
 * 接收走 SCI_readCharNonBlocking()（读不到就返回 0），所以 ISR 里不会卡住。
 *
 * ⚠ 两条必须记住的约定：
 *   1. SCI_ReadMulti() 是按 Count 个字节硬读，不判 FIFO 里有没有那么多，
 *      读不到会返回 0 —— 帧解析必须自己靠帧头/长度过滤无效 0。
 *   2. ISR 里那个 #if 用的宏是 MYUART_MODE_SEL，而本工程定义的是 MYSCI_MODE_SEL，
 *      名字对不上 → 该分支恒不成立，FIFO 清标志这段目前是编译不进去的；
 *      切到 HW_FIFO 模式时必须先把宏名改对，否则 RXFF 标志不会自动清。
 */

#include "MySCI.h"
uint16_t SCI_Error_State=(SCI_RXSTATUS_PARITY | SCI_RXSTATUS_OVERRUN | SCI_RXSTATUS_FRAMING | SCI_RXSTATUS_ERROR);
uint16_t SCI_Error=0;
MySCI SCI0;

/*=============================================通用写接口===================================*/
/**
 * @brief  连续发送多字节数据（统一阻塞发送）。
 * @note   调用 SCI_writeCharArray()，该库函数会自己判断 FIFO 是否开启并选对路径；
 *         函数返回时数据已经全部推给硬件，可以立刻发下一串。
 * @param  self   MySCI 句柄指针。
 * @param  Data   待发数据缓冲区。
 * @param  Count  字节数，0 ~ 65535。
 * @return 无。
 */
 void SCI_WriteMulti(MySCI *self, uint8_t *Data, uint16_t Count)
 {
      SCI_writeCharArray((uint32_t)self->handle,(const uint16_t *)Data,Count);//会自动判断是否开启FIFO
 }
 /*=============================================通用读接口===================================*/
 /**
  * @brief  从接收 FIFO 连读 Count 个字节到句柄的 rx_buf。
  * @note   用非阻塞读（读不到返回 0），因此不会卡在中断里；
  *         代价是"没数据时读到 0"，帧同步要靠上层判断。
  * @note   Count 不得超过 MYSCI_RX_BUF_LEN，本函数不做长度检查。
  * @param  self   MySCI 句柄指针。
  * @param  Count  要读的字节数，1 ~ MYSCI_RX_BUF_LEN。
  * @return 无。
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
 * @brief  SCI 对象初始化：绑基址、清缓冲、开接收中断、挂读写方法。
 * @note   外设本身（波特率、帧格式、引脚）由 SysConfig 配好，本函数只开
 *         RXRDY/BRKDT 中断，不改通信参数。
 * @param  self    MySCI 句柄指针，通常传 &SCI0。
 * @param  handle  SCI 模块基地址（SCIA_BASE 等）。
 * @return 无。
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

/**
 * @brief  读接收状态寄存器，出现错误位就软件复位 SCI。
 * @note   判据是 SCI_Error_State（奇偶/溢出/帧错误/一般错误）任一置位；
 *         SCI_performSoftwareReset() 会重同步收发器并清掉状态，属于"自愈"手段。
 * @param  self  MySCI 句柄指针。
 * @return 无。
 */
void MySCI_Check_Error(MySCI *self)
{
        //检查SCI寄存器进而判断是否出现错误复位寄存器可清除错误
        SCI_Error = SCI_getRxStatus((uint32_t)self->handle);
        if((SCI_Error & SCI_Error_State) > 0)
        {
        SCI_performSoftwareReset((uint32_t)self->handle);
        }
}

/**
 * @brief  SCI0 接收中断：连读 10 个字节，第二字节为 0x55 时翻转 LED2。
 * @note   0x55 只是一个"链路活着"的心跳判据，用来代替完整协议；
 *         真正做通信时应改成帧头校验 + 长度校验。
 * @note   清 PIE 应答必须在函数末尾，且要在读完数据之后 ——
 *         提前应答等于允许中断重入，会把 rx_buf 读乱。
 * @return 无。
 */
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
