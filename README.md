# RX26T MTU3/4 中断代码耗时测量实验

[English](README.en.md) ｜ [历史说明（原样保留）](README_Kim.md)

## 1. 为什么做这个实验

在电机控制等周期性控制系统中，通常希望知道一段 ISR 内部代码到底占用了多少时间。只看主频不能回答这个问题：编译优化、访存、中断位置、函数调用都会影响实际耗时。本工程利用 MTU3/4 周期性中断、同一 MTU3.TCNT 计数值以及 PB4 示波器标记形成两种交叉核验的测量口径。被测代码是 5/10/20 µs 的 BSP 软件延时，方便校准测量方法，不是电机 FOC 的性能测试。

> 本页按当前版本源文件和工程配置核对。早期 `README_Kim.md` 记载的是以 CMTW0 和 100 次采样为中心的另一实现描述；现有 ISR 已改读 MTU3.TCNT，不能直接套用旧数据。未重新编译、烧录或取得实测波形。

![计数器与 GPIO 观测窗口](docs/mtu-timing.svg)

## 2. 软件及硬件配置

| 项目 | 当前工程记录 |
| --- | --- |
| MCU | RX26T，工程器件 R5F526TFCxFP |
| IDE / 编译器 | e² studio Managed Build，HardwareDebug，CC-RX v3.05.00，C99、UTF-8、RXv3 |
| BSP | r_bsp 7.41 |
| 时钟 | HOCO 16 MHz，PLL ×15、÷1，PLL 240 MHz；ICLK/PCLKC/PCLKA 120 MHz，PCLKB/PCLKD 60 MHz |
| MTU | MTU3/4 互补 PWM 模式 3，PCLKC/1；TGIA3 优先级 15，不跳过中断 |
| GPIO | PB4，Smart Configurator 引脚分配 30，GPIO CMOS 输出，初始低 |
| 电机/PWM 输出 | 6 路 MTU 输出均关闭；本例无需逆变器、电机或负载 |
| CMTW0 | 配置仍生成但当前 ISR 不使用它；PCLKB/8、32 位，CMWCOR=7499 |
| 输出 | 通过 printf，BSP 用户 charput 未启用；默认调试端口，不等同物理 UART |

硬件推荐：适配上述器件的目标板、支持 RX26T 的调试器、示波器/逻辑分析仪。先断开任何功率驱动级。在板级原理图上确认 PB4 对应的实际连接器和 3.3/5 V I/O 供电条件（仓库未给出原理图或实际板型号），探头接 PB4，参考地选板上 GND；不要把 GPIO 接到外部高压域。

## 3. Smart Configurator 与寄存器

配置文件：[.scfg](RX26TFCDFP_MTU34_interrupt_measurement_timer.scfg)。生成代码：[MTU 初始化](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4.c)、[PORT](src/smc_gen/Config_PORT/Config_PORT.c)、[CMTW0](src/smc_gen/Config_CMTW0/Config_CMTW0.c)、[BSP 配置](src/smc_gen/r_config/r_bsp_config.h)。

| 量 | 源中设定 | 解释 |
| --- | ---: | --- |
| MTU3/4 分频 | 1 | 120 MHz，理想分辨率 8.333 ns/tick |
| PWM 周期 | 100 µs | SC 显示 12000 tick；TCDRA=TCBRA=0x1770=6000，对应名义 10 kHz 对称周期 |
| 死区 | 10 µs | TDDRA=0x04B0=1200 |
| MTU3 初始 TCNT | 1200 | 配置读取点不是普通自由运行计数器 |
| TGRA/TGRC | 0x1C20=7200 | TGIA3 触发条件；实际计数方向/中断相位以手册与波形确认 |
| TGRB/TGRD 等 | 100 | 输出未启用，不据此宣称 PWM 占空比 |
| TOERA | 6 路禁用 | 测时实验不驱动功率级 |
| CMTW0 | 7.5 MHz（名义） | 60 MHz/8，约 133.33 ns/tick；不是当前转换公式的时钟 |

计数值换算：`T_us = ΔCNT × 1e6 / 120e6`。当前代码采用 **start − stop**，只有计数在整个窗口持续向下且未跨越换向/回绕，差值才对应经过的时钟数。若上数或跨越边界，uint32 减法可能下溢得到异常大的值；不能简单改 abs() 掩盖问题。PB4 的高脉冲覆盖读取计数、延时、差值及浮点换算，略宽于 start→stop 的计数测量区间。它也不覆盖 ISR 入口/返回的全部开销。

| 延时参数 | 理想计数（仅时钟换算） | 理想时间 |
| ---: | ---: | ---: |
| 5 µs | 600 | 5 µs |
| 10 µs | 1200 | 10 µs |
| 20 µs | 2400 | 20 µs |

这些是预期数，不是测量结果。实际值需结合反汇编、延时函数和示波器判断。

## 4. 代码结构及执行流程

- [main](src/RX26TFCDFP_MTU34_interrupt_measurement_timer.c)：启动 MTU3/4，等待 `printf_flag` 为 1；仅打印一次，随后每 1000 ms 在主循环延时。
- [TGIA3 ISR](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4_user.c)：PB4置高 → 读取 MTU3.TCNT → 按索引 % 3 选择延时 → 读取 TCNT → 差值换算 → PB4置低 → 索引加一；达到数组长度后设置完成标记。
- [生成的硬件初始化](src/smc_gen/general/r_cg_hardware_setup.c)：初始化 PORT、MTU3/4、CMTW0；初始化并不表示 CMTW0 已启动。
- [默认字符输出](src/smc_gen/r_bsp/mcu/all/lowlvl.c)：BSP 默认通过调试端口写字符；若需要独立 UART 输出，必须单独配置和验证该链路。

## 5. 复现实验（先解决配置不一致）

1. 导入 existing project，选择 HardwareDebug，确认 CC-RX 3.05.00 与芯片型号；保留生成代码的用户区。
2. 在编译前核对宏：**.cproject 定义 TIMER_SAMPLE_NUM=500，而 main 内再次定义 300**。ISR 侧使用工程宏；主循环使用本地定义。统一宏来源、检查预处理结果和警告，再验证数组长度/打印数。不要把 300 或 500 当成已实测的有效样本数。
3. 主文件部分 START/STOP 外部声明使用旧 CMTW 变量名，但当前 ISR 数组及采集是 MTU3；未调用的声明与真实链接符号应分开查证。若要使用这些数组，先统一命名；本次文档不改程序。
4. 连接调试器和 PB4 探头，使用工程目标构建、下载，检查启动后 TGIA3 中断正常进入。观察 PB4 相邻上升沿间隔是否接近配置周期，然后测高电平 5/10/20 µs 三组的分布。
5. 停止采集后在调试器观察样本索引、原始起止/差值数组、浮点时间数组及 `printf_flag`；记录 `printf` 实际输出路径。没有调试器/终端时，等待式字符输出可能阻塞。
6. 对比三组 count diff 的 min/max/平均与 PB4 高宽，标出差值口径和测量设置。检查 TCNT 是否跨上下数的转折点；不要将配置周期、理论 tick 与实际 ISR 响应时间混为一谈。

## 6. 已知限制与改进建议

- 目前并非 ISR 从入口到退出的完整周期测量；如果要量整个 ISR，应在入口/退出增加标记并考虑反汇编开销。
- MTU3 是双向计数，长窗或错误中断相位会使简单减法失效。可考虑选择独立连续递增定时器，确认计数位宽、清零周期与真实时钟后重新验证。
- 样本长度和变量命名需要清理，且 ISR 与主循环共享的完成标志应检查可见性（如 volatile 或适当同步），修改后完整回归。
- CMTW0 名义 7.5 MHz，CMWCOR=7499 对应约 1 ms 清零间隔；若改回它做参考测时，不能继续用 120 MHz 换算。
- 未确认目标板、探头、编译优化、实测波形或最新构建结果；不将旧 README 的示例精度称为本版验证。保留原厂代码版权和授权头部。

