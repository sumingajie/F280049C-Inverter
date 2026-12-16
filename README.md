# F280049C-Inverter

**一套面向电力电子数字控制的工程架构模板**，以 TI TMS320F280049C 单相 DC-AC 逆变器作为参考实现。

工程按 **App / Algo / Bsp / Hardware** 四层组织：外设驱动句柄化封装、控制算法与硬件解耦且可跨平台编译、中断与后台任务分工明确，并完整实现了采样标定链、ePWM 移相、CMPSS + TripZone 硬件保护、OLED/按键/DAC 观测链路。做 Buck/Boost、PFC、三相逆变或电机驱动时，只需替换 `App/` 下的拓扑模块与 `c2000.syscfg` 的引脚/外设配置，其余骨架可以直接复用。

## 工程架构

```
                 main.c（系统入口：上电初始化 → 主循环任务 / 故障中断）
                                    │
                      App/  应用编排层（拓扑与控制策略）
                      ├─ APP_Deps  初始化顺序、PWM 中断回调、按键任务、依赖开关清单
                      └─ DCAC      单相逆变参考实现：开环 / 电压环(主机) / 电流环(从机)
                                    │ 只允许向下依赖
        ┌───────────────────────────┼──────────────────────────────┐
   Algo/  纯算法层            Bsp/  板级驱动层              Hardware/  模块驱动
   Sin  Qpr  Pid              Timer (ePWM 句柄/移相)        OLED (SSD1306 128x64)
   Filter  RMS                MyADC  MyDAC  Comper          └─ 传输走 Bsp 的 MyI2C
   Algo_Math / Algo_Types     MyI2C  MySCI  Key
   / Algo_Utils
        └───────────────────────────┼──────────────────────────────┘
                 device/ + C2000Ware driverlib + c2000.syscfg（外设/引脚配置）
```

| 层 | 职责 | 关键内容 | 约束 |
| --- | --- | --- | --- |
| **App** | 电力电子拓扑与业务编排 | `APP_Deps` 装配初始化/中断/按键任务；`DCAC` 逆变控制与采样标定链 | 只向下依赖 Algo/Bsp/Hardware；跨层依赖统一登记在 `APP_Deps.h` 开关宏里 |
| **Algo** | 控制算法库 | `Qpr` 准谐振、`Pid` 位置式 PI、`Filter` 滑动平均/陷波/带通、`RMS` 整周期块有效值、`Sin` 正弦发生器、`Algo_Math` 数学后端、`Algo_Types` 类型适配、`Algo_Utils` 限幅/DPWM 零序注入 | 纯 C、零硬件依赖，可脱离芯片在 PC 上编译，可同时编到 STM32 与 TI C2000 |
| **Bsp** | 板级外设驱动 | `Timer`（ePWM 周期/比较/启停/移相）、`MyADC`、`MyDAC`、`MyI2C`、`MySCI`、`Comper`（CMPSS 保护）、`Key`（4 键状态机） | 只做寄存器级读写并封装成"句柄 + 方法"，不含业务逻辑；命名向 STM32 HAL 对齐（ARR/CCR、Start/Stop） |
| **Hardware** | 外设模块驱动 | `OLED` + 字库（江协科技开源例程，底层改走 `MyI2C`） | 不含控制逻辑，上屏前只写显存 |
| **device / SysConfig** | 芯片支持与配置 | driverlib、启动文件、链接脚本、`c2000.syscfg`、`targetConfigs/` | `CPU1_FLASH`、`CPU1_RAM` 为 CCS 构建生成目录，已被 `.gitignore` 忽略 |

### 分层设计要点

- **单向依赖**：`App → Algo / Bsp / Hardware`，算法层不 include 任何芯片/HAL 头文件；检测到反向依赖就说明分层被破坏了。
- **依赖开关**：`App/Inc/APP_Deps.h` 用 `APP_USE_*` 宏统一登记 App 用了哪些模块，新增/裁剪跨层依赖只改一处；`APP_PLATFORM` 在 STM32 / TI 间切换平台，并自动映射数学后端。
- **句柄化封装**：`MyPwm_t`、`MyI2C`、`MySCI`、`Key`、`PI_t`、`QPR_t`、`RMS_Block_Auto_t`、`SinGen_t`、`DCAC_Handle_t` 等均把状态收进结构体，接口统一为 `xxx_Init / xxx_Update / xxx_Reset`，可多实例并存（控制器本体除外，见已知限制）。
- **中断与后台分级**：控制中断只做浮点运算与寄存器写；开方、OLED 刷新、按键事件分发、故障显示全部放在主循环。
- **无锁握手**：`RMS` 用 `ready` 三态（累加中 / 可读 / 已取走）在中断与后台之间交接，不关中断、不加临界区。

## 实时数据流与调度

```
ePWM1 时基（10 kHz，TBPRD=5000，增减计数，PWM1 为同步源）
  ├─ SOCA  ──► ADC0/ADC1/ADC2 各 SOC0~SOC5 同拍转换
  │              └─ ADCINT1 中断：清标志 → 把 3×6 路结果搬到 adc_1 / adc_2 / adc_3
  ├─ 周期中断 ──► INT_PWM1_ISR ──► TI_PWM1_Callback ──► DCAC 控制函数
  │                    读 adc_1[0](电感电流) / adc_1[1](输出电压)
  │                    → 控制器算调制比 m → 单极性倍频换算两路 CCR → 写 PWM1/PWM2 CMPA
  └─ 同步脉冲（CTR=0）──► PWM2 / PWM3 相位装载，Timer_SetPhaseDeg() 移相
CMPSS1 / CMPSS2（DAC 阈值 3.0 V）──► ePWM TripZone 硬件封波
  ├─ CBC：本周期封波、下周期自动恢复；Comper_CheckCBCTrip() 边沿计数，超限升级 OSHT
  └─ OSHT：锁存停机 ──► TZ 中断只置 g_tzOstFlag ──► 主循环提示 Iout_max，按 Key4 清除
主循环：OLED 显示 / Key_Task 按键任务 / RMS_Block_Auto_CalcBack 后台开方 / 故障处理
CPUTimer：按键扫描状态机节拍（单击/双击/长按/连发）
DAC1 / DAC2：把 sin_val、QPR_Out、ADC 原始值等中间量送示波器观测
```

### 控制链路（DCAC 参考实现）

- **开环** `DCAC_Single_Phase_Open()`：给定调制比 M（0~1），直接生成 SPWM 比较值，仅用于看波形；`DCAC_SPWM_MODE` 可选单极性倍频（默认）或双极性。
- **主机（电压环）** `DCAC_Single_Phase_Principal()`：正弦参考 + 输出电压前馈提供工作点，QPR 只修残差，输出限幅 ±0.98。
- **从机（电流环）** `DCAC_Single_Phase_Subordinate()`：中断喂数 → 整周期块 RMS（主循环开方）→ 换算成 A → PI 给正弦幅值 → QPR 跟踪 → 限幅写 CCR；RMS 结果滞后一个基波周期（20 ms），属设计如此。
- **采样标定链**：ADC 12 bit、3.0 V 满量程、1.65 V 零点；电流 41.67 mV/A 经 2:1 分压 → 83.34 mV/A（12.0 A/V）；电压 34.91 V/V；换算宏集中在 `App/Inc/DCAC.h`。

### 模板复用步骤（新建一个拓扑工程）

1. **配置外设**：在 `c2000.syscfg` 中按原理图配置引脚、ePWM、ADC SOC、CMPSS、DAC、I2C/SCI，生成 `CPU1_FLASH/syscfg/board.c`。
2. **复用或新增 Bsp 驱动**：`Timer`、`MyADC`、`MyDAC`、`Comper`、`Key`、`MyI2C`、`MySCI` 已按句柄封装，新外设照同样风格（`xxx_Init` + 句柄方法）补充。
3. **挑选算法**：从 `Algo/` 取用 PI、QPR、滤波器、RMS、Sin；三相应用放开 `Sin.c` 里被注释的 `Sin_Num[1]/[2]`，需要不连续调制时用 `Algo_Utils.h` 的 `get_DPWM()`。
4. **编写 App 拓扑模块**：仿照 `DCAC.c` 提供 `xxx_Init / 开环 / 闭环入口`，统一在此读写 CCR、喂采样、做限幅。
5. **装配**：在 `APP_Deps.c` 中按"板级驱动 → 保护阈值 → `Timer_Init()` → 拓扑 Init → 启动按键定时器"的顺序初始化；在 `TI_PWM1_Callback()` 挂控制入口；在 `Key_Task()` 增加交互。
6. **标定与验证**：先标定采样方向与换算系数，再验证开环波形，最后逐环闭合。

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `main.c` | 上电初始化、主循环（OLED / RMS 后台运算 / 按键任务）、TripZone 故障中断 |
| `App/Inc`、`App/Src` | `APP_Deps`（依赖清单/初始化/回调/按键任务）、`DCAC`（单相逆变的三种运行入口与标定链） |
| `Algo/Inc`、`Algo/Src` | `Sin`、`Qpr`、`Pid`、`Filter`、`RMS`、`Algo_Math`、`Algo_Types`、`Algo_Utils` |
| `Bsp/Inc`、`Bsp/Src` | `Timer`、`MyADC`、`MyDAC`、`MyI2C`、`MySCI`、`Comper`、`Key` |
| `Hardware/Inc`、`Hardware/Src` | OLED 驱动与字库 |
| `device/` | 器件支持文件与 TI C2000Ware driverlib |
| `c2000.syscfg` | SysConfig 外设配置 |
| `targetConfigs/` | 调试器配置（XDS110） |
| `28004x_generic_*_lnk.cmd` | Flash / RAM 链接脚本 |

## 硬件与外设资源（参考实现）

| 外设 | 配置 |
| --- | --- |
| 主控 | TMS320F280049C，12 bit ADC，片上 DAC / CMPSS |
| ePWM1 / ePWM2 | 10 kHz 控制节拍（TBPRD = 5000，增减计数），互补输出带死区（RED/FED = 15），构成单相全桥两桥臂；PWM1 为同步源并产生 SOCA 与周期中断 |
| ePWM3 | 预留通道（带死区与相位装载，用于移相/同步测试） |
| ADC0 / ADC1 / ADC2 | 各 6 路 SOC0~SOC5，由 EPWM1_SOCA 统一触发，SOC5 转换结束产生 ADCINT1；代码中关闭 Burst Mode 保证采样周期恒定 |
| CMPSS1 / CMPSS2 | 过流保护，内部 DAC 阈值 3.0 V，经数字比较子模块接入 ePWM TripZone（DCAEVT1/DCBEVT1 为 OSHT，DCAEVT2/DCBEVT2 为 CBC） |
| DAC1 / DAC2 | 观测通道，把内部变量输出到示波器 |
| I2C0 | GPIO26 (SDA) / GPIO27 (SCL)，驱动 OLED |
| SCI0 | GPIO28 (RX) / GPIO29 (TX) |
| 按键 / LED | Key1 GPIO59、Key2 GPIO34、Key3 GPIO58、Key4 GPIO40；LED1 GPIO33、LED2 GPIO25 |

## 快速开始

1. 安装 **Code Composer Studio 20.x** 与 **C2000Ware 26.01.00.00**（提供 driverlib）
2. 在 CCS 中 `Project → Import CCS Projects`，选择本目录；确认工程变量 `COM_TI_C2000WARE_INSTALL_DIR` 指向本机 C2000Ware 安装路径
3. 编译配置选择 `CPU1_FLASH`（或 `CPU1_RAM`），Build 后通过 XDS110 烧录运行
4. 上电 OLED 显示 `Init_OK`：
   - **Key1 / Key2**：给定值 `V_target` 加减 0.1（钳位 0~30）
   - **Key3**：启停（翻转 `g_runFlag` 并开/停 PWM1、PWM2）
   - **Key4**：清屏 + 解除 TripZone 锁停 + 翻转 LED1

## 模板使用注意与已知限制

- `Timer_Init()` 必须在 `DCAC_Single_Init()` 之前调用（后者要读 TBPRD 算 `half_arr`）
- ADC 不要开启 Burst Mode，否则轮询指针会把 SOC 槽挪来挪去，中断间隔不固定（`main.c` 已兜底关闭）
- 中断里只做纯计算：OLED 刷新、延时、printf 一律留在主循环
- 交流采样必须先标定**采集方向**：若 QPR 的 `kr` 很小才能稳定工作，通常说明电压/电流采样方向反了
- 控制器本体（PI / 两个 QPR / RMS）目前是 `DCAC.c` 里的全局实例，一个工程同一时刻只能跑一条控制路径；多实例请改为句柄成员
- 主机入口的 `V_target` 尚未接入计算（幅值写死 20）；`DCAC.c` 内仍有手写的采样换算公式，与 `DCAC.h` 的标定宏并存，移植到新硬件时需要一并统一
- 本工程仅实现单相 SPWM；`DCAC.h` 中三线/四线/DPWM 的说明来自 STM32 版本，TI 侧未实现对应代码
- 实测记录：从机在逆变器供电时电压采样会耦合高频噪声导致输出抖动，改用交流源供电正常；主机、从机负载调整率均接近 0

## 许可证

[MIT](LICENSE)