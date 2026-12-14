# STM32 桌面宠物机器人 · FreeRTOS 重构版

> **GitHub 仓库**：https://github.com/fffly4u/stm32-deskpet-freertos-rework

> 基于 STM32F103C8T6 的智能桌面宠物，将原开源裸机工程重构为 **FreeRTOS 多任务架构**。支持语音 / 蓝牙双通道控制，16 种动作、7 种表情、电量显示与呼吸灯；并新增**上电自动演示模式** + **蜂鸣器电子背景音乐**，无需外部输入即可边"唱"边循环展示全套动作。
>
> **本次重构的核心**：把「串口中断里跑业务逻辑 + 主循环忙等轮询」的裸机架构，改造成「中断只投递消息 + 队列解耦 + 多任务抢占调度」的 RTOS 架构。

---

## 📌 项目速览

| 项目 | 内容 |
|---|---|
| MCU | STM32F103C8T6（Cortex-M3，72MHz，64KB Flash / 20KB RAM） |
| 系统 | FreeRTOS V10.5.1（MIT 协议），抢占式调度，1ms 节拍 |
| 编译 | Keil MDK-ARM V5（ARMCC V5.06） |
| 资源占用 | Code 19206B · RO 9690B · RW 176B · ZI 11048B（含音乐版，-O2）|
| 通信 | USART1（语音，9600，已弃用）+ USART3（蓝牙，115200） |
| 外设 | 4 路舵机 PWM（TIM2）、尾巴舵机 + 呼吸灯 PWM（TIM3）、蜂鸣器 PWM（TIM4）、OLED I2C（软件）、ADC 电量检测 |

---

## 🔧 硬件功能

- **动作**：放松趴下、蹲下、站立、趴下、前进、后退、左转、右转、摇摆、摇尾巴、前跳、后跳、打招呼、伸懒腰、后腿拉伸等 16 种
- **表情**：睡觉、瞪眼、开心、狂热、大笑、普通、打招呼 7 种 OLED 表情
- **交互**：离线语音模块（SU-03T / CI-03T）或手机蓝牙下发 Hex 指令
- **自动演示**：上电 1.5s 后每 5s 自动切换一个动作，循环展示全套动作与表情；实时指令可即时抢占
- **背景音乐**：上电 1.5s 后由 **无源蜂鸣器** 循环演奏《The Weeknd - Reminder》的简化主旋律（Gm 调，片内简谱，PWM 电子音），无需外挂解码模块、无需 TF 卡
- **状态**：OLED 电量显示、可调运动/摇摆速度、RGB 呼吸灯开关

---

## 🏗 FreeRTOS 架构（重点）

### 裸机版的问题

原工程所有逻辑堆在 `main` 的 `while(1)` 里：

```c
while(1){
    Face_Config();        // 刷新 OLED
    PetAction_Perform();  // 执行动作（内部大量 Delay_ms 死等）
}
```

- 动作执行期间 `Delay_ms` **忙等空转**，CPU 被白白占用，OLED 刷新被拖慢
- 串口中断里直接调用 `PetAction_Judgmengt()` **改全局变量 + 跑业务逻辑**，中断执行时间不可控
- 一旦某个动作卡住，整个系统响应都变迟钝

### 重构后的任务划分

```
   USART1(语音)  USART3(蓝牙)  Task_Demo(自发)
         │             │              │  xQueueSend
         │  xQueueSendFromISR          │
         └─────────────┼──────────────┘
                       ▼
              ┌────────────────┐
              │ 命令队列 (16)   │  语音/蓝牙/演示 三路统一入口
              └────────┬───────┘
                       ▼
          ┌────────────────────────┐
          │ Task_CommandParser  P4 │  阻塞等队列，解析指令→更新状态
          └────────────┬───────────┘
                       ▼ (抢占)
          ┌────────────────────────┐
          │ Task_Action         P3 │  执行动作，用 vTaskDelay 让出 CPU
          └────────────┬───────────┘
                       ▼
          ┌────────────────────────┐
          │ Task_Display        P2 │  50ms 定时刷新表情/电量
          └────────────────────────┘

          ┌────────────────────────┐
          │ Task_Demo           P1 │  上电自动循环演示，走同一队列
          └────────────────────────┘

          ┌────────────────────────┐
          │ Task_Music          P1 │  逐音符演奏简谱，vTaskDelay 控制时值
          │   └─ TIM4_CH1(PB6) ─────┼──> 无源蜂鸣器（PWM 方波 → 音符频率）
          └────────────────────────┘   （每个音符期间任务阻塞让出 CPU）

   TIM3 20ms 中断（不调用任何 RTOS API，保持最高实时性）：
       ├─ 电量采样 GetCur_Power()
       └─ 呼吸灯 LED_Breathing()
```

| 任务 | 优先级 | 栈(words) | 触发方式 | 职责 |
|---|---|---|---|---|
| `Task_CommandParser` | 4（最高） | 128 | 队列阻塞 | 接收命令消息，翻译成动作/表情状态 |
| `Task_Action` | 3 | 256 | 常驻循环 | 执行舵机动作序列，延时用 `vTaskDelay` |
| `Task_Display` | 2 | 128 | `vTaskDelayUntil` 50ms | 刷新 OLED 表情与电量 |
| `Task_Demo` | 1（最低） | 128 | `vTaskDelay` 5s | 上电自动循环演示动作/表情，走同一队列 |
| `Task_Music` | 1（最低） | 128 | 上电延时 1.5s | 逐音符设 TIM4 PWM 频率，用 `vTaskDelay` 控制时值，循环演奏简谱 |

### 四处关键改动（面试讲这个）

1. **中断瘦身**：`USARTx_IRQHandler` 从「直接改全局变量 + 调判断函数」改为只做 `xQueueSendFromISR()` 投递一个 `CmdMsg_t{cmd, src}`，`portYIELD_FROM_ISR()` 在退出时请求切换。中断执行时间从不可控降到微秒级。

2. **队列解耦**：新建长度为 16 的命令队列，语音和蓝牙两路统一入口。中断与业务处理解耦，天然缓冲突发指令。

3. **忙等 → 阻塞延时**：动作函数里 61 处 `Delay_ms()` 全部替换为 `vTaskDelay(pdMS_TO_TICKS())`。延时期间任务进入阻塞态，CPU 切换给显示/解析任务，系统并发性与交互响应显著提升。

4. **上电自动演示任务**：新增最低优先级的 `Task_Demo`，上电后每 5s 通过**同一个命令队列**投递一条设置型指令，循环展示站立/前进/左右转/摇摆/前跳/打招呼/伸懒腰等全套动作与表情。演示不直接改全局变量，与真实控制共用数据通路；真实语音/蓝牙指令靠更高优先级的解析任务即时抢占生效。`DEMO_ENABLE` 置 0 即可关闭。这解决了硬件语音模块缺失/故障时项目"无法演示"的问题。用 `python tools/verify_demo.py` 可通过 SWD 实测动作自动循环。

5. **蜂鸣器音乐任务**：新增 `Task_Music`，用片内 PWM + 简谱让桌宠自己发声，不加任何解码模块。STM32F103 存不下/解不了 MP3（64KB Flash），故放弃解码、改走 **PWM 合成**：TIM4_CH1(PB6) 输出不同频率方波 = 不同音符，PSC=71 得 1MHz 计数钟，每个音符设 `ARR = 1MHz / 频率`、`CCR = ARR/2`（50% 占空比方波最响）。《Reminder》主旋律（Gm 调 / BPM 80 / Gm–Eb–Cm–Eb）编成 `MusicNote{频率, 时长ms}` 常量数组存于 Flash，任务逐音符调 `Buzzer_Play()` 设置 ARR 后用 `vTaskDelay` 等时长，期间**阻塞让出 CPU**，不干扰动作与演示任务；播完自动循环。这仍是一个 RTOS 设计点：用阻塞延时而非忙等来实现节拍。同时关闭悬空的 PA10 接收中断，避免语音模块噪声灌入命令队列。`MUSIC_ENABLE` 置 0 可一键关闭。接线与改谱方法见 `docs/音乐模块接线指南.md`。

> 中断优先级细节：使用 **NVIC 优先级分组 4**（4 位抢占优先级），调用 `xxxFromISR` API 的串口中断抢占优先级设为 6，满足 `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY=5` 的约束；TIM3 中断不调用任何 RTOS API，保留优先级 0。

---

## 📂 目录结构

```
STM32-Desktop-Pet-FreeRTOS/
├── README.md                     # 本文件
├── 桌面宠物-FreeRTOS-演示版.hex    # 可直接烧录的固件（含演示+音乐）
├── docs/
│   ├── 面试讲解.md                # 面试问答 + 讲解脚本
│   └── 音乐模块接线指南.md        # 蜂鸣器接线 + 简谱修改 + 演示流程
└── firmware/
    ├── Project.uvprojx           # Keil 工程（已配好 FreeRTOS 分组与头文件路径）
    ├── Start/                    # 启动文件、CMSIS 核心
    ├── Library/                  # STM32 标准外设库
    ├── User/
    │   ├── main.c                # 初始化 + 创建任务 + 启动调度器
    │   ├── freertos_tasks.c/.h   # 任务与队列实现（重构核心）
    │   └── stm32f10x_it.c        # 中断模板（SVC/PendSV/SysTick 已交给 FreeRTOS）
    ├── HardWare/                 # 外设驱动（PetAction 已改用 vTaskDelay）
    └── FreeRTOS/                 # FreeRTOS V10.5.1 内核源码（含 RVDS/ARM_CM3 port、heap_4）
```

---

## 🚀 编译与烧录

1. 用 Keil MDK V5 打开 `firmware/Project.uvprojx`
2. 直接 `Build`（已验证：**0 Error, 0 Warning**）
3. 用 ST-Link / FlyMcu 烧录 `桌面宠物-FreeRTOS-演示版.hex` 或 `firmware/Objects/Project.hex`
4. 想放音乐：按 `docs/音乐模块接线指南.md` 把无源蜂鸣器接到 PB6（+ GND），上电 1.5s 后自动循环演奏；不想加蜂鸣器也可直接烧录，桌宠照常自动演示动作

> 若 Keil 提示器件 Pack 缺失，安装 STM32F1xx_DFP 支持包即可。 FreeRTOS 源码已随工程提供，无需额外安装组件。

**命令行烧录（ST-Link + pyocd，已实测）**：本机 pyocd 内置只有 `stm32f103rc`（大容量 / 2KB 页）目标，直接拿来烧 C8T6（中容量 / 1KB 页）会报 `flash program page failure`。需加载 Keil 的 STM32F1xx_DFP Pack 以取得中容量 Flash 算法：

```bash
python -m pyocd list                       # 确认 ST-Link 已识别
python -m pyocd flash --pack "E:/stm32f1xx_dfp_pack.pack" -t stm32f103c8 桌面宠物-FreeRTOS-演示版.hex
```

`E:/stm32f1xx_dfp_pack.pack` 是把本机 `C:\Users\Lenovo\AppData\Local\Arm\Packs\Keil\STM32F1xx_DFP\2.4.1` 目录打包成的 .pack（CMSIS-Pack 本质是 zip）。成功输出形如 `programmed 28672 bytes (28 pages)`。烧完可用 SWD 读 TIM4 的 ARR（`0x40000800+0x2C`）验证音乐任务：ARR 在多个值间跳变即代表逐音符演奏正常。

---

## 🙏 致谢与许可

- 原始裸机工程与硬件开源作者：**Sngels_wyh**，立创开源平台 <https://oshwhub.com/sngelswyh/stm32-smart-desktop-pet>
- OLED 驱动：江协科技
- FreeRTOS 内核：Amazon / FreeRTOS，MIT License

本 FreeRTOS 重构版本仅用于学习与面试展示，转载请保留原作者署名。

---

## 🔗 简历项目描述

> **STM32 桌面宠物机器人（FreeRTOS 重构）** ｜ 独立开发
> - 将开源裸机方案重构为 FreeRTOS 多任务架构：拆分命令解析、动作执行、OLED 显示 3 个任务并按优先级抢占调度，解决原系统主循环忙等导致的响应迟滞问题。
> - 将串口中断中的业务逻辑迁移至消息队列：中断内仅用 `xQueueSendFromISR` 投递指令（USART1 语音 / USART3 蓝牙），解析交给独立任务，中断执行时间降至微秒级；通过 `portYIELD_FROM_ISR` 实现中断级任务唤醒。
> - 将动作逻辑中 61 处阻塞式 `Delay_ms` 替换为 `vTaskDelay`，延时期间主动让出 CPU；采用 `vTaskDelayUntil` 实现 50ms 稳定显示刷新。
> - 完成 FreeRTOS 在 STM32F103C8T6 上的移植与裁剪（heap_4、1ms 节拍、NVIC 分组 4），工程 Keil 编译 0 Error / 0 Warning。
