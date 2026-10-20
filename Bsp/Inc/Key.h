/*
 * 按键模块（Bsp 层）：4 个按键的扫描状态机 + 事件查询。
 *
 * 分工：
 *   Key_State_Machine()             —— 放在 1 kHz 定时器中断回调里、被调用前先 ÷20
 *                                      （见 Task.c），所以实际扫描频率是 **50 Hz**（20 ms 一拍）。
 *   Key_Check()/Key_Single_GetNum() —— 主循环侧查询"本拍发生了什么事件"。
 *
 * ⚠ 两条最容易搞错的约定：
 *   1. 所有时间常数（Key_Double_Time / Key_Long_Time / Key_Repeat_Time）的单位是
 *      **扫描拍数，不是毫秒**。按 50 Hz 算 1 拍 = 20 ms。
 *      一旦改了 Task.c 里的分频比，这三个手感参数的实际时长会同时改变，必须一起改。
 *   2. 结构体里被中断改写的字段都带 volatile（见下方成员注释）。
 *      主循环读它们才不会被编译器缓存/优化掉；以后新增字段时别漏。
 *
 */

 #ifndef __KEY_H__
 #define __KEY_H__

 #include "board.h"
 #include <stdint.h>
 #include <stdio.h>
 #include <stdlib.h>
 
 /**
  * @brief  引脚电平状态（引脚配了上拉，所以**按下 = 低电平**）。
  */
 typedef enum 
 {
     Key_High,      /* 高电平：松开 */
     Key_Low,       /* 低电平：按下 */
     Key_Null       /* 无效 / 尚未初始化 */
 }Key_State;
 
 /**
  * @brief  按键事件位（Key_Check() 的 Flag；同一个对象可同时置多位，存在 Key_Events 里）。
  * @note   Key_Hold 是"当前按住"，其余基本是"本拍发生了这个沿/动作"。
  */
 typedef enum 
 {
     Key_Hold=0x01,     /* 按住（持续满足） */
     Key_Down=0x02,     /* 按下沿：本拍刚按下 */
     Key_Up=0x04,       /* 抬起沿 */
     Key_Single=0x08,   /* 单击：按下→松开，且没进双击窗口 */
     Key_Double=0x10,   /* 双击：双击窗口内又按了一次 */
     Key_Long=0x20,     /* 长按：按住满 Key_Long_Time 拍 */
     Key_Repeat=0x40,   /* 长按之后的重复触发 */
     Key_Loosen,        /* 松开过程（内部用） */
     Key_Free           /* 空闲（内部用） */
 }Key_Event;
 
 /**
  * @brief  手感时间常数，单位是**扫描拍数**（50 Hz 下 1 拍 = 20 ms），不是毫秒。
  * @note   Key_Double_Time = 5 → 双击窗口只有 **100 ms**。人类双击一般 150~250 ms，
  *         所以双击**基本触发不了**；当前菜单只用单击和长按，所以一直没暴露。
  *         真要用双击，建议改到 13~15（≈260~300 ms）。
  * @note   Key_Long_Time = 100 → 2 s @50 Hz。
  * @note   改了 Task.c 里的分频比，这几个常数的实际时长会一起变，必须同步调。
  */
 typedef enum 
 {
     Key_Double_Time=8,
     Key_Long_Time=100,
     Key_Repeat_Time=5
 }Key_Times;
 
 /**
  * @brief  一个按键对象。
  * @note   handle + GPIO_PIN 决定读哪个引脚（read 函数指针就是干这个的）。
  * @note   ⚠ 中间那 5 个字段全部由**中断里**的 Key_State_Machine() 改写、
  *         主循环通过 Key_Check() 读，所以它们必须是 volatile ——
  *         否则编译器可以假定"这段时间没人动它"而缓存到寄存器里。
  *         以后加新字段时，同样要问一句"这个字段跨上下文吗"。
  */
 typedef struct Object_Key
 {
     void* handle;                        /* 端口基址（GPIO_TypeDef*） */
     uint16_t GPIO_PIN;                   /* 引脚号 */
     volatile uint16_t Key_Time;           /* 计时器：长按/双击/重复的拍数计数（中断写） */
     volatile Key_State Now_Key_States;   /* 本次扫描的电平（中断写） */
     volatile Key_State Last_Key_States;  /* 上次扫描的电平，用来判沿（中断写） */
     volatile Key_Event Key_Events;       /* 事件位集合（中断写，主循环读） */
     volatile uint8_t Key_Flag;           /* 内部标志（中断写） */
     /* 函数指针：返回Key_State，参数是自身对象指针self */
     Key_State (*read)(struct Object_Key* self);
 } Key;
 
 /**
  * @brief  初始化 4 个按键对象（对象取自 Key.c 里的静态数组，不会失败）。
  * @note   由 Start_Init() 调用一次。引脚在 Key.c 里写死：PE1 / PE0 / PB6 / PB5。
  * @return 无。
  */
 void Key_Init(void);
 
 /**
  * @brief  注销一个按键对象：把它从 Key_Number[] 里摘掉，避免留下悬空指针。
  * @note   本工程的按键对象来自静态池，不涉及动态内存，所以这个函数目前
  *         **没有被调用**；保留它是为了将来需要动态增删按键时有个正规出口。
  * @param  p  要注销的对象；为 NULL 时直接返回。
  * @return 无。
  */
 void Key_Destroy(Key* p);
 
 /**
  * @brief  按键扫描状态机：扫一遍 4 个按键，更新电平/事件/计时。
  * @note   ⚠ 在**定时器中断上下文**里调用（Task.c，1 kHz 中断里 ÷20 → 实际 50 Hz）。
  *         函数内不要做阻塞操作，也不要在别处（主循环）再调一次 ——
  *         它会改 Key_Time 等中断共享字段。
  * @return 无。
  */
 void Key_State_Machine(void);
 
 /**
  * @brief  查询第 Num 个按键有没有 Flag 里的事件（主循环用）。
  * @note   读的是 Key_Events 位，**不会清除**事件；事件由扫描状态机按拍更新。
  * @param  Num   按键序号 0~3（与 Key_Number[] 下标一致）。
  * @param  Flag  要查的事件位，见 Key_Event（可同时查多位）。
  * @return 1 有该事件；0 没有 / 序号越界 / 该按键未初始化。
  */
 uint8_t Key_Check(uint16_t Num,uint8_t Flag);
 
 /**
  * @brief  找出"本拍发生单击"的按键序号（菜单的按键消息来源）。
  * @note   按序号 0→3 顺序找，**返回第一个**单击的键；同拍多个单击只会返回最小的那个。
  * @return 0~3 按键序号；4（KEY_MAX_CNT+1）表示本拍没有单击。
  */
 uint8_t Key_Single_GetNum(void);
 
 /** 4 个按键对象的对外句柄；未初始化的元素为 NULL（初始化见 Key_Init）。 */
 #define KEY_MAX_CNT 4
 extern Key* Key_Number[KEY_MAX_CNT];
 
 /* 宏封装：一行调用read成员函数 */
 #define KEY_READ(obj) ((obj)->read((obj)))
 
 #endif
