#ifndef __FREERTOS_TASKS_H
#define __FREERTOS_TASKS_H

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"
#include "semphr.h"

/*===============================================================
 * freertos_tasks.h —— FreeRTOS 任务层对外接口
 *
 * 设计要点（面试可讲）：
 *  裸机版本在串口中断里直接调用 PetAction_Judgmengt() 修改全局
 *  状态并执行动作判断，属于「中断上下文中干重活」，会导致中断
 *  执行时间过长、响应其它中断变慢。
 *  FreeRTOS 版本把这条链路拆成：
 *      ISR --(xQueueSendFromISR)--> 命令队列 --> 指令解析任务
 *  中断只做「投递字节」这一件极轻的事，业务逻辑全部放到任务中。
 *===============================================================*/

/* 命令来源枚举：区分语音与蓝牙两路串口 */
typedef enum
{
    CMD_SRC_VOICE = 0,   /* USART1 离线语音模块 */
    CMD_SRC_BT,          /* USART3 蓝牙模块 */
    CMD_SRC_DEMO         /* 上电自动演示任务自发（不视作用户操作） */
} CmdSource_t;

/* 命令消息：一个字节的指令 + 它的来源通道 */
typedef struct
{
    uint8_t     cmd;     /* 指令码，如 0x33=前进 */
    CmdSource_t src;     /* 来源：语音 / 蓝牙 */
} CmdMsg_t;

/* 全局队列句柄（在 freertos_tasks.c 中定义） */
extern QueueHandle_t g_cmdQueue;

/* 各任务函数名（main.c 创建任务时使用） */
void Task_CommandParser(void *argument);   /* 高优先级：解析命令、更新状态 */
void Task_Action(void *argument);          /* 中优先级：执行舵机动作序列 */
void Task_Display(void *argument);         /* 低优先级：刷新 OLED 表情/电量 */
void Task_Demo(void *argument);            /* 最低优先级：上电自动循环演示 */
void Task_Music(void *argument);           /* 音乐播放：上电自动循环播放背景音乐 */

/* 演示模式配置：把 DEMO_ENABLE 设为 0 即可关闭上电自动演示 */
#define DEMO_ENABLE              1
#define DEMO_IDLE_MS             5000     /* 每条演示指令的间隔（ms） */

/* 音乐模式配置：DEMO 演示时用无源蜂鸣器(PB6)演奏简谱旋律 */
#define MUSIC_ENABLE             1

/* 提供给 main.c 调用：创建队列与全部任务 */
void FreeRTOS_TaskInit(void);

#endif /* __FREERTOS_TASKS_H */
