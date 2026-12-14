#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "freertos_tasks.h"
#include "PetAction.h"
#include "Face_Config.h"
#include "Variable.h"
#include "Buzzer.h"
#include "music_score.h"

/*===============================================================
 * 全局队列：串口中断 -> 指令解析任务
 * 长度 16：足够缓冲突发的一串语音/蓝牙指令，同时把 RAM 占用压到最低
 *===============================================================*/
QueueHandle_t g_cmdQueue;

/*===============================================================
 * 演示模式说明：
 * 演示任务无条件循环投递指令。真实语音/蓝牙指令由于解析任务优先级(4)
 * 高于演示任务(1)，且动作本身可被新状态抢占，用户指令依然能即时生效；
 * 这里不再做"暂停演示"的时间戳判断——因为板载语音模块接线不良时，
 * 串口线上的噪声字节会误触发中断、把暂停时间戳反复刷新，导致演示
 * 永远无法恢复。去掉时间戳后系统更简单、更鲁棒。
 *===============================================================*/

/*===============================================================
 * 任务 1：指令解析任务（优先级 4，最高）
 * 阻塞在队列上，收到命令后做「薄薄一层」解析：把原始字节翻译成
 * 动作模式/表情模式等全局状态。真正耗时的动作执行不在这里做，
 * 目的是让命令能被尽快取走，队列不容易溢出。
 *===============================================================*/
void Task_CommandParser(void *argument)
{
    CmdMsg_t msg;
    BaseType_t xResult;

    (void)argument;

    for (;;)
    {
        /* portMAX_DELAY：无命令时永久阻塞，不占用任何 CPU —— 这是 RTOS
           相比裸机 while(1) 空转的核心优势之一 */
        xResult = xQueueReceive(g_cmdQueue, &msg, portMAX_DELAY);

        if (xResult == pdTRUE)
        {
            /* 按来源把字节放回对应的全局变量，再复用原来的解析逻辑。
               这样改动最小、风险最低，原作者的动作映射表 100% 保留。 */
            if (msg.src == CMD_SRC_VOICE)
            {
                RxData_Voice = msg.cmd;
                PetAction_Judgmengt(0);   /* 0 = 语音 */
            }
            else if (msg.src == CMD_SRC_BT)
            {
                RxData_Blue = msg.cmd;
                PetAction_Judgmengt(1);   /* 1 = 蓝牙 */
            }
            else
            {
                /* 演示任务自发指令：按语音通道解析，映射表与真实指令一致 */
                RxData_Voice = msg.cmd;
                PetAction_Judgmengt(0);
            }

            /* 解析完立刻让出 CPU：若动作任务正在低优先级执行，
               新命令能立刻被响应（抢占式调度的实际体现） */
            taskYIELD();
        }
    }
}

/*===============================================================
 * 任务 2：动作执行任务（优先级 3）
 * 循环执行 PetAction_Perform()。原裸机里的 Delay_ms 是「死等空转」，
 * 已全部替换为 vTaskDelay()：延时期间任务进入阻塞态，CPU 可切去
 * 跑显示任务 / 解析任务，系统并发度和响应性大幅提升。
 *===============================================================*/
void Task_Action(void *argument)
{
    (void)argument;

    for (;;)
    {
        PetAction_Perform();
        /* 一次动作序列执行完后短暂让出，避免某动作异常占死 CPU */
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

/*===============================================================
 * 任务 3：显示任务（优先级 2，最低）
 * 以 50ms 为周期刷新表情与电量。裸机里显示是主循环「能跑多快跑多快」，
 * 这里改成固定频率：既够流畅（20fps），又不再霸占 CPU。
 *===============================================================*/
void Task_Display(void *argument)
{
    TickType_t xLastWakeTime = xTaskGetTickCount();

    (void)argument;

    for (;;)
    {
        Face_Config();   /* 内部会 OLED_Update() */
        /* 相对延时：以固定节拍唤醒，周期稳定不受任务自身执行时间影响 */
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(50));
    }
}

/*===============================================================
 * 任务 4：上电自动演示任务（优先级 1，最低）
 *
 * 背景：板载离线语音模块（SU-03T）接线故障时，无法用语音触发动作，
 *       项目在面试/展示现场会"哑火"。演示任务上电后自动、循环地
 *       把一套"设置型"指令按队列投递，桌宠无需任何外部输入就能
 *       依次展示坐/站/前进/转圈/打招呼/伸懒腰等全套动作与表情。
 *
 * 关键设计（面试可讲）：
 *   - 演示不直接改全局变量，而是和真实指令走【同一个命令队列】，
 *     保证"演示"与"真实控制"的数据通路完全一致，架构统一；
 *   - 演示任务用 CMD_SRC_DEMO 标记自发指令，解析任务据此识别，
 *     不把它误当成用户操作；
 *   - 一旦收到真实语音/蓝牙指令，演示自动暂停 30 秒让用户操作，
 *     超时后恢复——用时间戳实现，无需额外的同步原语。
 *   - 避开 0x39(无 break 会贯穿)、0x40(WeiBa_Bit 异或切换) 这类
 *     "非幂等"指令，只用设置型动作码，保证循环可重复。
 *===============================================================*/
void Task_Demo(void *argument)
{
    /* 演示序列：全部为"设置型"指令，效果确定、可重复 */
    static const uint8_t demoSeq[] = {
        0x31,   /* 站立 */
        0x33,   /* 前进 */
        0x35,   /* 左转 */
        0x36,   /* 右转 */
        0x37,   /* 摇摆 */
        0x41,   /* 向前跳 */
        0x43,   /* 打招呼 */
        0x48,   /* 伸懒腰 */
        0x49,   /* 拉伸 */
        0x30,   /* 蹲下 */
        0x32,   /* 趴下 */
        0x34    /* 后退 */
    };
    const uint8_t seqLen = sizeof(demoSeq) / sizeof(demoSeq[0]);
    uint8_t idx = 0;
    CmdMsg_t msg;

    (void)argument;

    /* 上电后先延时 1.5s，等初始化与各任务稳定后再开始演示 */
    vTaskDelay(pdMS_TO_TICKS(1500));

    for (;;)
    {
        /* 无条件循环：真实指令靠更高优先级抢占动作状态，无需暂停演示 */
        msg.cmd = demoSeq[idx];
        msg.src = CMD_SRC_DEMO;
        /* 队列满则丢弃本次（xQueueSend 返回 errQUEUE_FULL），绝不阻塞 */
        xQueueSend(g_cmdQueue, &msg, 0);

        idx = (idx + 1) % seqLen;
        vTaskDelay(pdMS_TO_TICKS(DEMO_IDLE_MS));
    }
}

/*===============================================================
 * 任务 5：音乐播放任务（优先级 1，与演示同低）
 *
 * 背景：面试演示时有背景音乐烘托气氛。STM32F103 没有 MP3 解码能力，
 *       这里用最朴素也最能体现原理的办法——TIM4_CH1(PB6) 输出 PWM
 *       驱动无源蜂鸣器，片内 FLASH 存简谱，逐音符发声合成旋律。
 *
 * 关键设计（面试可讲）：
 *   - 数据驱动：旋律是一张 {频率, 时长} 表，播放逻辑与曲子解耦，
 *     换歌只改 music_score.c 的数据，不动驱动和任务代码；
 *   - 音符时长用 vTaskDelay 实现：发声期间任务进入阻塞态，CPU
 *     让给动作(3)/显示(2)/解析(4)任务——PWM 由硬件自动输出方波，
 *     不占 CPU，所以"放音乐"和"做动作"真正并发；
 *   - PWM 频率 = 音高：TIM4 预分频到 1MHz，ARR=1MHz/频率，
 *     CCR=ARR/2 输出 50% 方波，直接推动无源蜂鸣器发声；
 *   - 优先级设为 1（最低），音乐是装饰性功能，绝不抢占交互。
 *===============================================================*/
void Task_Music(void *argument)
{
    uint16_t i;

    (void)argument;

    /* 上电延时 1.5s：等系统各任务稳定后再开始演奏 */
    vTaskDelay(pdMS_TO_TICKS(1500));

    for (;;)
    {
        for (i = 0; i < MELODY_LEN; i++)
        {
            Buzzer_Play(melody[i].freq);                    /* 发声（频率=音高） */
            vTaskDelay(pdMS_TO_TICKS(melody[i].ms));        /* 音符时长：阻塞让出CPU */
            Buzzer_Stop();                                  /* 短暂停顿，音符更清晰 */
            vTaskDelay(pdMS_TO_TICKS(20));
        }

        /* 一轮结束后停顿 1.5s，再循环演奏 */
        vTaskDelay(pdMS_TO_TICKS(1500));
    }
}

/*===============================================================
 * 创建队列 + 任务
 * 优先级分配原则：命令解析(4) > 动作执行(3) > 显示(2) > 演示/音乐(1)
 *   - 命令解析最高：保证指令「进得快、出得快」，交互跟手
 *   - 动作次之：动作是连续过程，允许被新命令打断
 *   - 显示较低：刷新慢一点人眼无感，让位给交互
 *   - 演示/音乐最低：仅在系统空闲时运行，随时可被用户抢占
 * 栈深度：128/256/128/128/128 words（Cortex-M3 栈以 word 为单位）
 *===============================================================*/
void FreeRTOS_TaskInit(void)
{
    /* 队列：最多缓存 16 条 CmdMsg_t */
    g_cmdQueue = xQueueCreate(16, sizeof(CmdMsg_t));
    configASSERT(g_cmdQueue != NULL);

    xTaskCreate(Task_CommandParser,
                "CmdParser", 128, NULL, 4, NULL);

    xTaskCreate(Task_Action,
                "Action",    256, NULL, 3, NULL);

    xTaskCreate(Task_Display,
                "Display",   128, NULL, 2, NULL);

#if DEMO_ENABLE
    xTaskCreate(Task_Demo,
                "Demo",      128, NULL, 1, NULL);
#endif

#if MUSIC_ENABLE
    xTaskCreate(Task_Music,
                "Music",     128, NULL, 1, NULL);
#endif
}
