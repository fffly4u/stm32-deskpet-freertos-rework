#include "stm32f10x.h"                  // Device header
#include "FreeRTOS.h"
#include "task.h"

#include "OLED.h"
#include "BlueTooth.h"
#include "Voice.h"
#include "Servo.h"
#include "Face_Config.h"
#include "PowerDetection.h"
#include "Led_Breathing.h"
#include "Timer.h"
#include "Buzzer.h"
#include "freertos_tasks.h"

/***************************************************************************************
  * 基于 STM32F103C8T6 的桌面宠物 —— FreeRTOS 重构版
  *
  * 原始工程作者：Sngels_wyh（开源，https://oshwhub.com/sngelswyh/stm32-smart-desktop-pet）
  * 本版本在其基础上做 FreeRTOS 移植重构，用于学习 / 面试展示。
  *
  * 裸机版  ->  FreeRTOS 版 的三处关键改动：
  *   1) 串口中断不再直接跑业务逻辑，改为 xQueueSendFromISR 投递命令到队列；
  *   2) 命令解析 / 动作执行 / OLED 显示 拆成 3 个独立任务，按优先级抢占调度；
  *   3) 动作里的毫秒级忙等 Delay_ms 改为 vTaskDelay，延时期间主动让出 CPU。
  *
  * 原项目地址：https://oshwhub.com/sngelswyh/stm32-smart-desktop-pet
  ***************************************************************************************/

int main(void)
{
    /* ---------- 第一阶段：硬件初始化（调度器启动前，SysTick 尚未被 RTOS 接管） ---------- */
    GetBattery_Init();     // 电量检测初始化
    Servo_Init();          // 舵机初始化（TIM2 四路 PWM）
    OLED_Init();           // OLED 初始化
    Timer_Init();          // TIM3 初始化：20ms 周期中断，做电量采样与呼吸灯
    BlueTooth_Init();      // 蓝牙 USART3 初始化（115200）
    Voice_Init();          // 语音 USART1 初始化（9600）
    /* SU-03T 已弃用：关闭悬空的 PA10 接收中断，避免噪声灌入命令队列干扰演示 */
    USART_ITConfig(USART1, USART_IT_RXNE, DISABLE);
    Buzzer_Init();         // 无源蜂鸣器 TIM4_CH1(PB6)：PWM 演奏简谱音乐

    /* 上电默认表情 */
    OLED_ShowImage(0, 0, 128, 64, Face_eyes);
    OLED_Update();

    /* ---------- 第二阶段：创建 FreeRTOS 资源（队列 + 3 个任务） ---------- */
    FreeRTOS_TaskInit();

    /* ---------- 第三阶段：启动调度器，从此 main 不再返回 ---------- */
    vTaskStartScheduler();

    /* 正常不会执行到这里；若走到说明堆内存不足，任务创建失败 */
    for (;;)
    {
    }
}

/*===============================================================
 * TIM3 周期中断（20ms）：只做「电量采样 + 呼吸灯 PWM」两件轻量的
 * 周期性工作，保持原有实时性。注意这里不调用任何 FreeRTOS API，
 * 因此不受「中断优先级必须 >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY」
 * 的限制，可以安全使用最高抢占优先级 0。
 *===============================================================*/
void TIM3_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM3, TIM_IT_Update) == SET)
    {
        GetCur_Power();      // 电量检测（累加滤波）
        LED_Breathing();     // 呼吸灯

        TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    }
}
