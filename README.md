# F280049C-Inverter

基于 TI **TMS320F280049C** 的单相 DC-AC 逆变器控制工程（CCS + SysConfig + C2000Ware driverlib）。
10 kHz 控制中断、50 Hz 正弦输出，单极性倍频 SPWM，支持开环 / 电压环（主机）/ 电流环（从机）三种运行方式。

## 功能特性

- **单相全桥 SPWM**：单极性倍频调制（默认，两桥臂互补，带死区），可在 `DCAC.h` 选择双极性模式
- **三种运行入口**（同一时刻只跑一种）
  - `DCAC_Single_Phase_Open()`：开环，给定调制比 M（0~1），只看波形
  - `DCAC_Single_Phase_Principal()`：电压环（主机），正弦参考 + 输出电压前馈 + QPR 修残差
  - `DCAC_Single_Phase_Subordinate()`：电流环（从机），整周期块 RMS → PI 给幅值 → QPR 跟踪，给定单位直接是 A
- **硬件过流保护**：片上 CMPSS 比较器 + 内部 DAC 阈值 → ePWM TripZone 封波，支持 CBC（本周期封波自动恢复）与 OSHT（锁存停机，需按键复位）
- **板级驱动**：ADC 三模块 × 6 路 SOC（EPWM1_SOCA 同步触发）、DAC 观测内部变量、I2C OLED 显示、4 键扫描状态机、SCI、CPU Timer
- **控制算法层与硬件解耦**：`Algo/` 下的 PID、QPR、滤波器（滑动平均 / 陷波 / 带通）、正弦发生器、块 RMS 均为纯 C，零器件依赖，可单独移植到 STM32/PC

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `main.c` | 上电初始化、主循环（OLED 显示 / RMS 后台运算 / 按键任务）、TripZone 故障中断 |
| `App/` | 业务装配层：`APP_Deps`（初始化顺序、按键任务、PWM 中断回调）、`DCAC`（单相逆变、采样标定链） |
| `Algo/` | 纯算法：`Sin`、`Qpr`、`Pid`、`Filter`、`RMS`、`Algo_Math`（数学后端）、`Algo_Types`（C28x 8 位类型适配）、`Algo_Utils` |
| `Bsp/` | 板级驱动：`Timer`（ePWM 启停/比较/移相）、`MyADC`、`MyDAC`、`MyI2C`、`MySCI`、`Comper`（CMPSS 保护）、`Key` |
| `Hardware/` | OLED 驱动与字库 |
| `device/` | 器件支持文件与 TI C2000Ware driverlib |
| `c2000.syscfg` | SysConfig 外设配置（引脚、ePWM、ADC、CMPSS、I2C、SCI、Timer） |
| `targetConfigs/` | 调试器配置（XDS110） |
| `28004x_generic_*_lnk.cmd` | Flash / RAM 链接脚本 |

## 硬件与外设资源

| 外设 | 配置 |
| --- | --- |
| 主控 | TMS320F280049C，12 bit ADC，片上 DAC / CMPSS |
| ePWM1 / ePWM2 | 10 kHz 控制节拍（TBPRD = 5000，增减计数），互补输出带死区，构成单相全桥两桥臂；PWM1 产生 SOCA 触发 ADC、产生控制中断，PWM2 与之同步 |
| ePWM3 | 预留通道（已配置死区与相位装载，用于移相 / 同步测试） |
| ADC0 / ADC1 / ADC2 | 各 6 路 SOC0~SOC5，统一由 EPWM1_SOCA 触发，SOC5 转换结束产生 ADCINT1 中断；已在代码中关闭 Burst Mode 保证采样周期恒定 |
| CMPSS1 / CMPSS2 | 过流保护，DAC 阈值 3.0 V，输出接 ePWM TripZone |
| DAC1 / DAC2 | 把 `sin_val`、`QPR_Out` 等内部变量送到示波器观测 |
| I2C0 | GPIO26 (SDA) / GPIO27 (SCL)，驱动 OLED |
| SCI0 | GPIO28 (RX) / GPIO29 (TX) |
| 按键 / LED | Key1 GPIO59、Key2 GPIO34、Key3 GPIO58、Key4 GPIO40；LED1 GPIO33、LED2 GPIO25 |

## 采样标定链

- ADC 12 bit，满量程 3.0 V ↔ 4095 counts，1.65 V 为零点偏置
- 电流：传感器 41.67 mV/A，经 2:1 分压后进 ADC → 83.34 mV/A，即 12.0 A/V
- 电压：34.91 V/V
- 换算宏集中在 `App/Inc/DCAC.h`（`ADC_CNT_TO_V` / `ADC_CNT_TO_A` / `ADC_CNT_AC_TO_A`），RMS 输出已扣直流，换算电流用 `ADC_CNT_AC_TO_A()`

## 控制方案简述

- **控制节拍**：ePWM1 中断 10 kHz → `TI_PWM1_Callback()` → 从机电流环 `DCAC_Single_Phase_Subordinate()`
- **电流环（从机）**：中断里累加、主循环开方的整周期块 RMS 得到电流有效值 → 位置式 PI 输出正弦幅值 → QPR 跟踪 → 限幅 ±0.98 → 按单极性倍频写 CCR1/CCR2
- **电压环（主机）**：正弦参考 + 输出电压前馈给工作点，QPR 只修残差
- **启停与故障**：`g_runFlag` 控制启停；OSHT 故障置位 `g_tzOstFlag` 并在主循环提示 `Iout_max`，需按 Key4 清除

## 快速开始

1. 安装 **Code Composer Studio 20.x** 与 **C2000Ware 26.01.00.00**（提供 driverlib）
2. 在 CCS 中 `Project → Import CCS Projects`，选择本目录；确认工程变量 `COM_TI_C2000WARE_INSTALL_DIR` 指向本机 C2000Ware 安装路径
3. 编译配置选择 `CPU1_FLASH`（或 `CPU1_RAM`），Build 后通过 XDS110 烧录运行
4. 上电 OLED 显示 `Init_OK`：
   - **Key1 / Key2**：给定值 `V_target` 加减 0.1（钳位 0~30）
   - **Key3**：启停（翻转 `g_runFlag` 并开/停 PWM1、PWM2）
   - **Key4**：清屏 + 解除 TripZone 锁停 + 翻转 LED1

## 使用注意

- `Timer_Init()` 必须在 `DCAC_Single_Init()` 之前调用（后者要读 TBPRD 算 `half_arr`）
- ADC 不要开启 Burst Mode，否则轮询指针会把 SOC 槽挪来挪去，中断间隔不固定（`main.c` 已做兜底关闭）
- 中断里只做纯计算：OLED 刷新、延时、printf 一律留在主循环
- 交流采样的**采集方向**必须先标定：若 QPR 的 `kr` 很小才能稳定工作，通常说明电压/电流采样方向反了
- 实测记录：从机在逆变器供电时电压采样会耦合高频噪声导致输出抖动，改用交流源供电正常；主机、从机负载调整率均接近 0
- 本工程仅实现单相 SPWM；`DCAC.h` 中三线 / 四线 / DPWM 的说明来自 STM32 版本，TI 侧未实现对应代码

## 许可证

[MIT](LICENSE)