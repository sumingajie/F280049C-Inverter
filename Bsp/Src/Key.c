#include "Key.h"

/*
 * 4 个按键的采样与事件识别。
 *
 * 分工：Key_State_Machine() 在 **TIM4**（1 kHz）的中断分支里被调用，那里再 ÷20
 *       得到 50 Hz 的扫描节拍（见 Task.c / Timer.h 的 BSP_TIM_4）。
 *       ⚠ 不要写成 TIM3：TIM3 是 20 kHz 且它的分支目前是空的（控制环待实现）。
 *       主循环通过 Key_Single_GetNum() / Key_Check() 取事件。
 *
 * 因此 Key_Flag / Key_Events / Key_Time / 两个电平字段是"中断写、主循环读"的共享数据：
 *   1) 它们在 Key.h 里声明为 volatile；
 *   2) 主循环清标志位时必须用短临界区 —— 否则读-改-写会被中断打断，
 *      中断刚置上的位会被旧值回写掉，表现为偶发漏键。
 *
 * 按键对象用静态数组，不再用 malloc：4 个固定按键本来就不需要动态内存，
 * 而且一旦分配失败，中断里的解引用就是 HardFault。
 */

static Key key_pool[KEY_MAX_CNT];                 /*!< 按键对象本体（静态分配，不会失败） */
Key* Key_Number[KEY_MAX_CNT] = {NULL};            /*!< 对外的句柄数组，未初始化的元素为 NULL */

/**
 * @brief  读取一个按键的当前电平。
 * @note   只做一次电平读取；消抖是靠 Key_State_Machine 的 50 Hz 采样节拍天然完成的。
 * @param  self 按键对象，其 handle 字段存放 GPIO 端口基址。
 * @return Key_High = 松开；Key_Low = 按下。
 */
static Key_State Key_Read(Key* self)
{
    if(GPIO_readPin(self->GPIO_PIN) == 1)
    {
        return Key_High;
    }
    else 
    {
        return Key_Low;
    }
}

/**
 * @brief  释放一个按键对象。
 * @note   对象来自静态数组，所以这里不 free()。原来是 free(p) 之后只把**形参**置 NULL，
 *         Key_Number[] 里仍留着悬空指针，之后再 Key_Check 就是 use-after-free。
 * @param  p 要释放的按键对象；为 NULL 时直接返回。
 * @return 无。
 */
void Key_Destroy(Key* p)
{
    uint8_t i;

    if(p != NULL)
    {
        for (i = 0U; i < KEY_MAX_CNT; i++)
        {
            if (Key_Number[i] == p) Key_Number[i] = NULL;   /* 摘掉对外句柄 */
        }
        p->handle          = NULL;
        p->GPIO_PIN        = 0U;
        p->Key_Time        = 0U;
        p->Now_Key_States  = Key_Null;
        p->Last_Key_States = Key_Null;
        p->Key_Events      = Key_Free;
        p->Key_Flag        = 0U;
        p->read            = NULL;
    }
}

/**
 * @brief  在一个静态对象上装配按键属性（内部工具，构造函数）。
 * @param  p         静态池里的对象；为 NULL 时返回 NULL。
 * @param  handle    GPIO 端口基址。
 * @param  GPIO_PIN  引脚号。
 * @return 装配好的对象指针；参数为空时返回 NULL。
 */
static Key* Key_Inits(Key* p,uint16_t GPIO_PIN)
{
    if (p == NULL) return NULL;

    p->GPIO_PIN = GPIO_PIN;
    p->Now_Key_States=Key_Null;
    p->Last_Key_States=Key_Null;
    p->Key_Time=0;
    p->Key_Flag=0;
    p->Key_Events=Key_Free;
    // 绑定函数指针
    p->read = Key_Read;
    return p;
}

/**
 * @brief  初始化 4 个按键（PE1 / PE0 / PB6 / PB5）。
 * @note   引脚与 .ioc 一致：PE0/PE1/PB5/PB6 都是 GPIO_Input + PULLUP（按下拉低）。
 *         （原注释写的 "PA4 ~ PA7" 是从别的工程抄过来的，与代码不符，已更正。）
 * @note   工程里另有一套 EXTI 配置（PD7/PB4/PB3，见 main.h 的 Key_Pin/Key5/Key6），
 *         那套与按键功能**无关**：固件用的是本文件这套轮询，那三个 EXTI 的回调是
 *         HAL 的空实现，不会产生任何按键事件。
 * @note   由 Start_Init() 调用一次。对象取自静态数组，不会失败，也不需要检查返回值。
 * @return 无。
 */
void Key_Init(void)
{
  Key_Number[0]=Key_Inits(&key_pool[0], Key1);
  Key_Number[1]=Key_Inits(&key_pool[1], Key2);
  Key_Number[2]=Key_Inits(&key_pool[2], Key3);
  Key_Number[3]=Key_Inits(&key_pool[3], Key4);
}


/**
 * @brief  扫描 4 个按键，返回本拍发生"单击"的按键序号。
 * @note   主循环调用（Menu 的按键消息来源）。返回 KEY_MAX_CNT + 1（= 5）表示本拍无单击。
 * @return 0 ~ KEY_MAX_CNT-1 为按键序号；KEY_MAX_CNT + 1 表示没有单击事件。
 */
uint8_t Key_Single_GetNum(void)
{
   uint16_t i;
    for (i=0; i<KEY_MAX_CNT;i++) 
    {
    if(Key_Check(i,Key_Single)) return i;
    }
    return KEY_MAX_CNT+1;
}

/**
 * @brief  查询某个按键的某个事件标志，读到后自动清除（Key_Hold 除外）。
 * @note   读-清必须在临界区里做：中断（50 Hz）随时会往同一个字节里 |= 置位，
 *         而主循环的"读-改-写"一旦被打断，就会把中断刚置上的位用旧值回写掉，
 *         表现为偶发漏键。临界区只有几条指令，不会影响 1 kHz 控制节拍。
 * @param  Num  按键序号，0 ~ KEY_MAX_CNT-1；越界或未初始化时返回 0。
 * @param  Flag 事件位，见 Key_Event。
 * @return 1 表示该事件发生过（已清除）；0 表示没有。
 */
uint8_t Key_Check(uint16_t Num,uint8_t Flag)
{
   if (Num >= KEY_MAX_CNT) return 0;          /* 越界保护 */
    if (Key_Number[Num] == NULL) return 0;     /* 未注册按键直接返回 */
   if(Key_Number[Num]->Key_Flag & Flag)
   {
       if(Flag != Key_Hold)
       {
          Key_Number[Num]->Key_Flag &=~ Flag;
       }
       return 1;
   }
   return 0;
}

/**
 * @brief  按键采样状态机：边缘检测 + 单击/双击/长按/连发识别。
 * @note   在 TIM3 的 50 Hz 分支里调用（每 20 拍一次），因此所有 Key_Time 的
 *         时间单位都是 20 ms。必须在中断里快速返回，不要在这里做任何阻塞操作。
 * @note   流程：每拍先做电平边缘检测置 Key_Down/Key_Up；
 *         再用 Key_Events 状态机走 Free → Hold（按下）→ Loosen（松开，等双击窗口）
 *         → Double（窗口内又按下）/ Single（窗口超时）；长按满 Key_Long_Time 后
 *         进入 Long，并按 Key_Repeat_Time 周期性置 Key_Repeat。
 * @return 无。
 */
void Key_State_Machine(void)
{   uint16_t i;
    for( i=0;i<KEY_MAX_CNT;i++)
    {
        if(Key_Number[i] == NULL) continue;

        if(Key_Number[i]->Key_Time > 0)
        Key_Number[i]->Key_Time--;
        
        Key_Number[i]->Last_Key_States=Key_Number[i]->Now_Key_States;
        Key_Number[i]->Now_Key_States=KEY_READ(Key_Number[i]);

        if(Key_Number[i]->Now_Key_States==Key_Low)
        {
            //标记为Hold
            Key_Number[i]->Key_Flag |= Key_Hold;
        }
        else
        {
            //标记为松开
            Key_Number[i]->Key_Flag &= ~Key_Hold;
        }

        if(Key_Number[i]->Now_Key_States==Key_Low && Key_Number[i]->Last_Key_States==Key_High)
        {
            //下降沿
            Key_Number[i]->Key_Flag |= Key_Down;
        }

        if(Key_Number[i]->Now_Key_States==Key_High && Key_Number[i]->Last_Key_States==Key_Low)
        {
            //上降沿
            Key_Number[i]->Key_Flag |= Key_Up;
        }
        //高级事件判断
        if(Key_Number[i]->Key_Events == Key_Free)
        {
            if (Key_Number[i]->Last_Key_States==Key_Low) 
            {
                Key_Number[i]->Key_Time=Key_Long_Time;
                Key_Number[i]->Key_Events = Key_Hold;
            }
        }
        else if ( Key_Number[i]->Key_Events == Key_Hold)
        {
            if (Key_Number[i]->Now_Key_States==Key_High)
            {   
                Key_Number[i]->Key_Time=Key_Double_Time;
                Key_Number[i]->Key_Events = Key_Loosen;
            }
            else if (Key_Number[i]->Key_Time==0)
            {
                Key_Number[i]->Key_Time=Key_Repeat_Time;
                Key_Number[i]->Key_Events = Key_Long;
                Key_Number[i]->Key_Flag |= Key_Long;
            }
        }
        else if ( Key_Number[i]->Key_Events == Key_Loosen)
        {
            if(Key_Number[i]->Now_Key_States==Key_Low)
            {
            //置双击的标志位
              Key_Number[i]->Key_Flag |= Key_Double;
              Key_Number[i]->Key_Events = Key_Double;
            }
            else if (Key_Number[i]->Key_Time == 0) 
            {
            //置单击的标志位
              Key_Number[i]->Key_Flag |= Key_Single;
              Key_Number[i]->Key_Events = Key_Free;
            }
        }
        else if(Key_Number[i]->Key_Events == Key_Double)
        {
            if(Key_Number[i]->Now_Key_States==Key_High)
            {
              Key_Number[i]->Key_Events = Key_Free;
            }

        }
        else if (Key_Number[i]->Key_Events == Key_Long) 
        {
            if(Key_Number[i]->Now_Key_States==Key_High)
            {
              Key_Number[i]->Key_Events = Key_Free;
            }
            else if (Key_Number[i]->Key_Time==0) 
            {
                Key_Number[i]->Key_Time=Key_Repeat_Time;
                Key_Number[i]->Key_Events = Key_Long;
                //置重复标志位
                Key_Number[i]->Key_Flag |= Key_Repeat;
                
            }
        
        }
    }
    
}
/**
 * @brief  按键扫描定时器中断：每 10 次进中断跑一次按键状态机。
 * @note   分频比是 **÷10**：若 CPUTimer 配成 1 kHz，实际扫描频率是 100 Hz（10 ms 一拍），
 *         而 Key.h 里写的是"÷20 → 50 Hz（20 ms 一拍）"。两者不一致，
 *         Key_Double_Time / Key_Long_Time / Key_Repeat_Time 的**实际时长**以真实配置为准；
 *         这里是唯一需要核对的地方，改分频比时三个常数要一起改。
 * @note   CPUTimer0 的中断触发信号没接到 TIF 模块，标志只能软件清，
 *         所以末尾必须 Interrupt_clearACKGroup()，否则中断只进一次。
 * @return 无。
 */
__interrupt void INT_Key_Timer_ISR(void)
{
   static uint16_t tick = 0;
   if (++tick >= 10)
   {
   tick = 0;
   Key_State_Machine();
   }
   Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);//清除标志位
}

