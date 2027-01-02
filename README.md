# 让 10 µs 在示波器上现形：RX26T 的 MTU3/4 中断测时实验

[English tutorial](README.en.md) · [早期实验说明](README_Kim.md)

假设你正在写一个 10 kHz 的电机控制中断。每 100 µs 就要回来算一次电流环，而算法里加了一段新代码。它到底花了 5 µs、10 µs，还是 20 µs？光看 MCU 有 120 MHz 的主频，显然回答不了这个问题。

这个仓库很适合做一个小实验：**不接电机、不接逆变器，只用一个 GPIO 和两个计数值，把中断里一段代码的时间变成可以看见、可以计算的东西。**

有趣的是，仓库里其实保留了两代方案。早期独立用 CMTW0 计时，后来直接借用产生 PWM 中断的 MTU3 计数器。第二种分辨率更高，但也埋着一个特别容易踩的坑：MTU3 是上下数，不是一只永远向前走的秒表。这篇文章就沿着这个真实变化来讲。

## 先接一根探头，暂时不用看代码

![工作台连接示意：MCU、PB4、E2 Lite 与探头](docs/mtu-workbench-zh.svg)

不必准备三相电机。工程已经把六路 MTU PWM 输出关闭，真正用来观察的外部波形只有 PB4。连接和条件如下：

| 手上的东西 | 怎么用 |
| --- | --- |
| RX26T 目标板 | 工程选的是 R5F526TFCxFP；具体板卡、连接器、供电电路没有随仓库提供 |
| E2 Lite | 保存的 HardwareDebug.launch 使用 E2 Lite、FINE 1.50（界面存值）、目标 R5F526TF，调试器供电关闭，目标电压设置 3.3 V；这是配置记录，不是已经实测的板电压 |
| 示波器/逻辑分析仪 | PB4 接测量通道，板上 GND 接参考端；Smart Configurator 中 PB4 分配到物理脚号 30 |
| 电源 | 按目标板设计使用独立低压电源；与调试器共地并核对实际 I/O 电平。先断开功率级 |

注意，板卡丝印有时不叫 PB4，要对着本板原理图确认连接器。GPIO 的初始化很直观：PODR 初始为低，PMR 选 GPIO，PDR 配置为输出，普通 CMOS 驱动。直接看 [Config_PORT.c 第 55–70 行](src/smc_gen/Config_PORT/Config_PORT.c#L55-L70)。

如果你只有示波器，已经能做这个项目的一半实验：看 PB4 的高电平宽度。另一半是 MCU 自己算出的时间，两者对比才有意思。

## 第一件事：为什么一只 120 MHz 的计数器能变成一把时间尺？

时钟每来一个有效边沿，计数器变一次。只要知道它两次读数之间走了多少格，就能换算时间。

- 本工程 MTU3/4 的计数时钟是 PCLKC / 1，PCLKC = 120 MHz。
- 一格就是 1 / 120,000,000 s = **8.333 ns**，或者 0.008333 µs。
- 如果两次读数差了 1,200，理想时间就是 1,200 × 0.008333 = **10 µs**。

先算这三组参考值，等会儿在调试窗口里就有概念了：

| 程序故意设置的延时 | 理想 tick 数 | 换算结果 |
| ---: | ---: | ---: |
| 5 µs | 600 | 5 µs |
| 10 µs | 1,200 | 10 µs |
| 20 µs | 2,400 | 20 µs |

表格没有使用示波器数据。真实的差值还会含读取计数器、分支选择、函数调用与访存开销，HOCO 的实际偏差也会改变 tick 对实际秒的换算。8.333 ns 是计数分辨率，不是整个测量系统的准确度。

## 为什么拿 PWM 定时器来测时间？

先在 [Smart Configurator 工程](RX26TFCDFP_MTU34_interrupt_measurement_timer.scfg) 打开 Clock、MTU3/4、PORT、CMTW0。这个工程特意选用电机控制常用的互补 PWM 模式 3，即使不输出 PWM，也能用这个周期性事件模拟实际控制 ISR 的工作环境。

配置里的数值不是凭空来的。Clock 页面指定 HOCO 16 MHz，PLL ×15、输入 ÷1，得到 240 MHz；ICLK、PCLKA、PCLKC 再 ÷2 得 120 MHz，PCLKB、PCLKD 则 ÷4 得 60 MHz。核对 [BSP 时钟配置](src/smc_gen/r_config/r_bsp_config.h) 与 SC 的 MTU_PCLK、CountingClock 接口。

| SC 页面 / 寄存器 | 值 | 翻译成工程语言 |
| --- | ---: | --- |
| MTU3/4 mode / clock | Complementary PWM mode 3 / Div1 | 120 MHz 计数，上下数 |
| Period / TCDRA、TCBRA | 100 µs / 0x1770 = 6000 | 名义对称周期 2 × 6000 / 120MHz = 100 µs，即 10 kHz |
| Dead time / TDDRA | 10 µs / 0x04B0 = 1200 | 1200 × 8.333 ns |
| 初始 MTU3.TCNT | 0x04B0 = 1200 | 有初值，不是自由运行秒表从零开始 |
| MTU3.TGRA / TGRC | 0x1C20 = 7200 | 本例 TGIA3 事件对应的比较值；不能把比较值直接当作实际进入 ISR 的计数 |
| MTU3/4 比较值 TGRB/TGRD 等 | 100 | 仅是当前生成配置，MTU 输出关闭 |
| TGIA3 中断 | 优先级 15、不跳过 | 由 MTU3 触发 CPU ISR，实际间隔仍要看 PB4 |
| TOERA | 6 路禁用 | 不驱动逆变器 |
| CMTW0 配置 | PCLKB/8，32 位，CMWCOR=7499 | 7.5 MHz；配置保留，当前 ISR 不用 |

对应代码在 [Config_MTU3_MTU4.c 第 68–112 行](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4.c#L68-L112)。需要先启动计数才能有中断：[Start 函数](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4.c#L124-L131) 使能 ICU 的 TGIA3，把 MTU3 和 4 同时启动。初始化 CMTW0 不等于启动了 CMTW0。

> 小提醒：互补 PWM 模式的上下数计数细节、死区、TGIA3 比较匹配和转折点要看 [RX26T 硬件手册 §22.3.8、§22.5](https://www.renesas.com/en/document/mah/rx26t-group-users-manual-hardware)。本文的 100 µs 是 SC 配置的名义周期，不冒充实际 ISR 示波器读数。

## 顺着 ISR 走一遍：这次中断究竟记录了什么？

下面这几行是理解整个仓库的入口。[完整的用户 ISR](src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4_user.c#L96-L128) 中，采样序号循环决定延时参数：

```c
PORTB.PODR.BIT.B4 = 1;
TIMER_COUNT_START[TIMER_SAMPLE_INDEX] = MTU3.TCNT;
// 中间的 switch：索引 % 3 = 0、1、2 时分别选择 5、10、20 µs
R_BSP_SoftwareDelay(delay_time, BSP_DELAY_MICROSECS);
TIMER_COUNT_STOP[TIMER_SAMPLE_INDEX] = MTU3.TCNT;
TIMER_COUNT_DIFF[TIMER_SAMPLE_INDEX] =
    TIMER_COUNT_START[TIMER_SAMPLE_INDEX] - TIMER_COUNT_STOP[TIMER_SAMPLE_INDEX];
TIMER_TIME_US[TIMER_SAMPLE_INDEX] =
    TIMER_COUNT_DIFF[TIMER_SAMPLE_INDEX] * TIMER_TICK_US;
PORTB.PODR.BIT.B4 = 0;
```

每次中断只做一次采样，然后索引加一。到数组长度时不再采集，只置 `printf_flag`。因此不是在同一次中断里连续做 5+10+20 µs，而是相邻三次中断分别执行三种延时。

![三个连续中断的 PB4 示意脉冲](docs/mtu-sampling-sequence-zh.svg)

假设中断真的每 100 µs 来一次，设置 5/10/20 µs 的高脉冲会以 300 µs 为一组重复。图是理论时间表，不是仓库中测得的波形；真实高电平还加上代码开销。

![PB4 和 start/stop 的位置关系](docs/mtu-timing-zh.svg)

这里我们有三只“秒表”：

| 你现在读的量 | 到底量了哪一段？ |
| --- | --- |
| PB4 上升沿到下一次上升沿 | 周期性中断之间的时间（还有进入时刻变化的影响） |
| PB4 高电平宽度 | 从置高到拉低；包含计数读取、选择延时、算差值、浮点换算以及 GPIO 写入位置的差异 |
| start 到 stop 计数差 | 两次 TCNT 读取时刻之间的时间，**不包括**后面的差值和浮点运算，也不包括完整 ISR 进出开销 |

如果第二、第三个值不完全相等，不必立刻怀疑定时器。两支秒表按下起止键的时刻本来就不同。假如目标是测整段 ISR，还需要进一步测中断申请到入口、入口到退出以及返回时刻，而不是把 PB4 一段脉宽当绝对值。

## 仓库里的历史版本其实藏着一个很好的对照实验

翻到 [2025-08-13 的旧 ISR](trash/2025-08-13-18-10-46/src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4_user.c#L48-L126)，就能找到早期 README 的原型：每次中断先清零、启动 CMTW0，读取起点和终点，用 `stop - start`，换算 ns，结束后再停止清零。

![两代计时方案对照](docs/mtu-timer-evolution-zh.svg)

| | 旧 CMTW0 方案（历史快照） | 当前 MTU3 方案 |
| --- | --- | --- |
| 时钟 | PCLKB / 8 = 60/8 MHz | PCLKC / 1 = 120 MHz |
| tick | 133.333 ns | 8.333 ns |
| 采集来源 | CMTW0.CMWCNT，32 bit | MTU3.TCNT，16 bit |
| 启停 | 每次清零启动，结束停止清零 | MTU3 随 PWM 运行 |
| 差值计算 | stop − start | start − stop |
| 结果单位 | ns（float） | µs（float） |
| 样本数 | 源码固定 100 | 工程宏 500，主文件 300，需核对 |

旧 CMTW0 的 CMWCOR=7499，若从 0 计到比较清零，名义周期 7500 / 7.5 MHz = 1 ms。早期测短窗（5/10/20 µs）通常不跨这个边界，但长窗仍需判断计数器是否重置。配置还在：[Config_CMTW0.c](src/smc_gen/Config_CMTW0/Config_CMTW0.c#L55-L75)。

旧的 [README_Kim.md](README_Kim.md) 里有 37/75/150 ticks 对应 4933.3/10000/20000 ns 的输出示例。数学换算没问题；5 µs 在 7.5 MHz 下理论上是 37.5 格，整数采样会落在相邻格附近。**它是历史文档的示例，不是当前版本的实测数据。** 当前 120 MHz 提高 16 倍 tick 分辨率，也改变了计数器的行为，不能只把宏替换一下就宣布精度提高 16 倍。

## 最值得深究的坑：start − stop 为什么可能不等于时间？

我们通常把定时器想成一个一直递增的数字，比如从 100 数到 700，就是经过 600 格。但这里用的是 PWM 的上下数计数器。它像来回走的电梯，数值变小不代表时间倒流；只比较起点终点，可能漏掉中间折返的路程。

![三种计数方向与差值错误](docs/mtu-counter-pitfalls-zh.svg)

用三个虚构计数区间做心算（不是实际 MTU 波形）：

| 情形 | start → stop | 真正走过的 tick | start − stop 结果 |
| --- | --- | ---: | ---: |
| 一直向下 | 1600 → 1000 | 600 | 600 |
| 一直向上 | 1000 → 1600 | 600 | uint32 下溢，4294966696 |
| 经过一个假想低端再上行 | 1000 → 0 → 200 | 1200 | 800 |

第二个例子一旦乘 0.008333 µs，会出现约 **35.79 秒** 的离谱时间，而真实区间只有 5 µs。第三个例子更危险，因为结果看起来像一个正常的几个微秒，却是错的。

所以设计这个测量法，必须确认每次 TGIA3 发生后，从 CPU 实际读 start 到读 stop 的全窗口都位于同一个下降段。**不能只取绝对值来“修复”结果。** 如果希望测任意一段较长算法，更稳妥的办法是使用独立单向连续计数器，核对位宽、分频、清零条件和回绕处理，再用 GPIO 同步校准。

## 上机前，用两处真实文件做一次配置体检

这个仓库还有两个能直接从源文件发现的细节，值得留下来防止白跑台架。

### 采 500 次还是打印 300 次？

[.cproject](.cproject) 的 HardwareDebug 编译宏有 `TIMER_SAMPLE_NUM=500`，但 [main 第 21 行](src/RX26TFCDFP_MTU34_interrupt_measurement_timer.c#L21-L36) 又写了 `#define TIMER_SAMPLE_NUM 300`。ISR 的数组长度与终止判断来自工程宏；主循环的打印长度来自本地宏。两处不同可能有宏重定义警告，也可能出现采完 500 次只打印 300 次的情况。具体以编译器预处理结果为准。

如果按 500 样本计算，5/10/20 µs 的循环理论分组分别为 167/167/166；只读前 300 个则恰好各 100 个。判断总数前，先把定义统一到一个公共配置源，再检查数组大小和终止索引，别把打印条数当采集条数。

main 部分 START/STOP 的外部声明仍映射到 CMTW 的旧名字，当前 ISR 对应的数组名字已改变；目前这两个声明没有被 main 用于计算或打印。若想在 main 中访问它们，需要统一实际定义和 extern。共享完成标志也要考虑 ISR/主循环之间的可见性（例如 volatile 或适当同步）。当前文档只解释源代码，不在仓库修改这些逻辑。

### printf 的数据从哪根线出来？

[main 第 42–61 行](src/RX26TFCDFP_MTU34_interrupt_measurement_timer.c#L42-L61) 在 `printf_flag == 1 && init_flag == 0` 时打印一次，之后在主循环延时 1000 ms：

```c
printf("TIMER_COUNT_DIFF[%d]: %d, time: %.1f us\r\n",
       i, TIMER_COUNT_DIFF[i], TIMER_TIME_US[i]);
```

这和真实 UART TXD 有区别。当前 BSP 的 `BSP_CFG_SCI_UART_TERMINAL_ENABLE = 0`、`BSP_CFG_USER_CHARPUT_ENABLED = 0`；[lowlvl.c](src/smc_gen/r_bsp/mcu/all/lowlvl.c) 默认通过调试端口 `BSP_PRV_E1_DBG_PORT` 等待并写字符。工程出现 printf 并不意味着 SCI 已经配置并能用 USB 转串口接收。需要直接通过 UART 测量时，另行配置实际 SCI、引脚和输出后端；没有合适调试终端时，等待输出可能阻塞。

这样设计的好处是 **不要在每次 100 µs ISR 都打印**，把输出移到采集以后，避免 printf 的巨大不确定延迟干扰被测区间。

## 真正复现，一步一步来

| 准备工具 | 已核对的信息 |
| --- | --- |
| 原项目 | [.project](.project)、[.cproject](.cproject)，e² studio Managed Build，HardwareDebug；导入而非新建空工程 |
| 编译器 | CC-RX v3.05.00，RXv3，C99，UTF-8；BSP 7.41 |
| SC 组件 | MTU3/4 1.11.0、CMTW0 2.3.0、PORT 2.4.1 |
| 调试 | [保存的启动配置](RX26TFCDFP_MTU34_interrupt_measurement_timer%20HardwareDebug.launch)（E2 Lite/FINE）；重新选择本地连接及实际供电 |
| 历史构建 | [HardwareDebug MAP](HardwareDebug/RX26TFCDFP_MTU34_interrupt_measurement_timer.map) 标记 2025-10-15，Linker 3.05.00；内含 MTU、CMTW、PORT 对象及 `PResetPRG` 位于 0xFFF80000，证明历史上存在链接产物，不能证明现在的源码能无警告重新构建 |
| 历史测量配置 | `measure.atkdl` 是仓库中的另一工件，当前未解读其二进制内容；不从文件名推断实测波形 |

1. 在 IDE 导入现有工程，先检查上面两处宏和符号，保留 SC 生成代码的 user code 区。统一后 Clean/Build，阅读编译警告和 MAP；不要直接拿旧 ABS 当新的构建。
2. 断开所有功率级，仅目标板上电，选择 E2 Lite/FINE 的合适连接方式，检查电压与目标器件；下载、运行到 main，确认 `R_Config_MTU3_MTU4_Start()` 执行。
3. **先看 PB4 有没有脉冲。** 没有的话检查 MTU.TSTRA、TGIA3 的 IEN/IPR、ISR 是否实际进入、PB4 是否 GPIO 输出。此时别先管 5 µs 精度。
4. **再看相邻上升沿。** 比较与 SC 的 100 µs 间隔是不是一致，保留完整的三个样本组；不要只看一根脉冲。
5. **然后量高电平宽度。** 分别统计 5、10、20 µs 对应的三组，记下示波器采样率、探头方式、触发位置、最小、最大、平均值。
6. 停止采集后，在调试器 Watch 查看真实链接符号（建议先查 MAP）、采样索引 `g_100_count`、原始 start/stop、diff、time 和 `printf_flag`；核对编译后数组长度。如果时间突然得到很大或不合理的值，回到上面的计数转折图验证。
7. 关闭日志后再重复一次，对比 PB4 和 TCNT。如果要比较不同代码/优化等级，保持时钟、计数器和标记口径一致；把实际记录和理论值分栏，不把计数分辨率写成运行精度。

一个好用的记录模板：

| 样本序号 | delay 参数（µs） | start | stop | diff | CPU 换算（µs） | PB4 高宽（µs） | 计数方向是否连续 |
|---:|---:|---:|---:|---:|---:|---:|---|
| 0 | 5 | 待实测 | 待实测 | 待实测 | 待实测 | 待实测 | 待复核 |
| 1 | 10 | ... | ... | ... | ... | ... | ... |
| 2 | 20 | ... | ... | ... | ... | ... | ... |

本次整理没有重新编译、烧录和连接示波器。仓库中的历史输出示例、旧 MAP 和源代码都是真正有价值的线索，但要与本次台架实测区分清楚。

到这里，再看最开头那个 10 kHz 电流环的问题：先确定时间尺和测量窗口，再把 5/10/20 µs 的校准延时换成需要评估的算法。知道自己量的是什么，比看到一个很漂亮的纳秒数字更重要。

原厂驱动文件、许可及版权头部保持原样；历史快照与 [README_Kim.md](README_Kim.md) 保留。本文只整理和解释经过核对的源文件。
