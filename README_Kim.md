 下面为你提供一份详细的项目说明文档，涵盖**实现原理**、**代码结构**、**宏定义说明**、**测试方法**和**注意事项**，便于后续维护和移植。

---

# RX26TFCDFP_MTU34_interrupt_measurement_timer 项目说明文档

## 一、项目功能简介

本项目基于瑞萨RX26T系列单片机，通过MTU3/4定时器和CMTW0定时器，实现对一段代码（延时）的高精度计时测量。通过中断服务函数自动采集多组计时数据，并将原始计数差值和换算后的时间（纳秒）缓存，最后通过串口打印输出，便于分析和调试。

---

## 二、实现原理

1. **定时器配置**  
   - 使用CMTW0定时器作为高精度计数器，主频为7.5MHz（可通过宏定义修改）。
   - 通过MTU3/4的TGIA3中断周期性触发测量流程。

2. **测量流程**  
   - 每次中断时，先清零CMTW0计数器并启动。
   - 设置一个GPIO（如PORTB.PODR.BIT.B4）为高，作为测量窗口标志。
   - 记录CMTW0当前值为起始计数。
   - 根据采样序号的不同，延时5/10/20微秒（可通过宏定义和switch灵活调整）。
   - 延时后再次读取CMTW0计数，得到终止计数。
   - 计算计数差值，并根据定时器主频换算为纳秒。
   - 关闭测量窗口，停止并清零CMTW0。
   - 采样计数加一，直到达到设定的采样次数。

3. **数据输出**  
   - 主循环检测到采样完成后，通过串口逐条打印每组原始计数差值和换算后的纳秒时间。

---

## 三、代码结构与宏定义说明

### 1. 主要文件

- `src/smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4_user.c`  
  — 中断服务、数据采集与缓存、定时器相关宏定义

- `src/RX26TFCDFP_MTU34_interrupt_measurement_timer.c`  
  — 主循环、数据打印、测试入口

### 2. 关键宏定义（便于后续移植和维护）

```c
#define TIMER_SAMPLE_NUM      100   // 采样次数，可根据需求修改
#define TIMER_COUNT_START     g_CMTW0_Count_start
#define TIMER_COUNT_STOP      g_CMTW0_Count_stop
#define TIMER_COUNT_DIFF      g_CMTW0_Count_diff
#define TIMER_TIME_NS         g_CMTW0_Time_ns
#define TIMER_SAMPLE_INDEX    g_100_count

#define TIMER_START()         R_Config_CMTW0_Start()
#define TIMER_STOP()          R_Config_CMTW0_Stop()
#define TIMER_CLEAR()         (CMTW0.CMWCNT = 0)
#define TIMER_READ()          (CMTW0.CMWCNT)
#define TIMER_CLOCK_HZ        (7500000U) // 定时器主频，单位Hz
#define TIMER_TICK_NS         (1000000000.0f / (float)TIMER_CLOCK_HZ) // 1 tick对应的纳秒数
```

**说明：**  
- 所有定时器相关变量、操作、参数都通过宏定义，后续切换定时器或调整参数只需修改宏定义部分，主逻辑无需变动。
- 采样数量、主频、变量名、时间单位等均可灵活调整。

---

## 四、测试方法

1. **编译与烧录**
   - 使用Renesas官方IDE（如e2 studio）编译工程并烧录到RX26T目标板。

2. **硬件连接**
   - 如需观测测量窗口，可用/逻辑分析仪示波器连接到PORTB.B4

3. **运行与数据采集**
   - 上电后，系统自动开始采集100组数据（可通过宏调整）。
   - 每组数据分别延时5/10/20微秒，循环切换。
   - 采集完成后，仿真器的调试会输出如下格式的数据：
     ```
     TIMER_COUNT_DIFF[0]: 37, time: 4933.3 ns
     TIMER_COUNT_DIFF[1]: 75, time: 10000.0 ns
     TIMER_COUNT_DIFF[2]: 150, time: 20000.0 ns
     ...
     ```
   - 其中`TIMER_COUNT_DIFF`为原始计数差值，`time`为换算后的纳秒时间。

4. **数据分析**
   - 可用Excel等工具对输出数据进行统计分析，评估延时精度和抖动。

---

## 五、注意事项与扩展

1. **定时器切换**
   - 若需更换为其他定时器，只需修改相关宏（如`TIMER_START()`、`TIMER_READ()`等）和主频宏`TIMER_CLOCK_HZ`。

2. **采样数量调整**
   - 只需修改`TIMER_SAMPLE_NUM`宏，相关数组和循环自动适配。

3. **时间单位切换**
   - 若需输出微秒或其他单位，只需调整`TIMER_TICK_NS`宏的计算方式和打印格式。

4. **端口与外设**
   - 如需更换测量窗口GPIO，只需修改`PORTB.PODR.BIT.B4`相关代码。

5. **移植性**
   - 代码高度模块化，便于移植到其他瑞萨RX系列或其他MCU平台。

---

## 六、原理图示意

```mermaid
sequenceDiagram
    participant MCU
    participant CMTW0
    participant MTU3/4
    participant GPIO

    MTU3/4->>MCU: 触发TGIA3中断
    MCU->>CMTW0: 清零并启动
    MCU->>GPIO: 输出高电平
    MCU->>CMTW0: 读取起始计数
    MCU->>MCU: 延时N微秒
    MCU->>CMTW0: 读取终止计数
    MCU->>CMTW0: 停止并清零
    MCU->>GPIO: 输出低电平
    MCU->>MCU: 计算差值并换算时间
    MCU->>MCU: 缓存数据
    MCU->>串口: 输出数据
```

---

## 七、常见问题

- **Q: 如何切换为CMT0等其他定时器？**  
  A: 只需修改宏`TIMER_START()`、`TIMER_STOP()`、`TIMER_CLEAR()`、`TIMER_READ()`和`TIMER_CLOCK_HZ`即可。

- **Q: 如何增加采样数量？**  
  A: 修改`#define TIMER_SAMPLE_NUM`，相关数组和循环自动适配。

- **Q: 输出时间精度不够怎么办？**  
  A: 可适当提高定时器主频，或调整时间单位（如输出皮秒）。

---

