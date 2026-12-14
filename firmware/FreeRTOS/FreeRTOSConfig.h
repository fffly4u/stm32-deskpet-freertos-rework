/*
 * FreeRTOSConfig.h
 * ----------------
 * FreeRTOS 内核配置文件 —— 针对 STM32F103C8T6 (Cortex-M3, 72MHz, 20KB RAM) 裁剪
 *
 * 关键配置说明（面试常问）：
 *  - configCPU_CLOCK_HZ = 72000000 : CPU 主频，决定系统节拍定时器的重装值
 *  - configTICK_RATE_HZ = 1000     : 1ms 一个 tick，vTaskDelay(1) 即延时 1ms
 *  - configMAX_PRIORITIES = 5      : 本工程只用 0~4 共 5 级优先级
 *  - configTOTAL_HEAP_SIZE = 8KB   : heap_4 动态内存池，20KB RAM 中留足余量给栈和全局
 *  - configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5 :
 *        抢占优先级数值 >=5 的中断里才能安全调用 xxxFromISR API
 *        （数值越小优先级越高，故 0~4 级中断不可调用 RTOS API）
 *  - configUSE_PREEMPTION = 1      : 抢占式调度，高优先级任务就绪即抢占
 */

#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* 让配置能拿到芯片的中断优先级位数定义 */
#include "stm32f10x.h"

/* ---------- 调度与时钟 ---------- */
#define configUSE_PREEMPTION                    1     /* 抢占式调度器 */
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configCPU_CLOCK_HZ                      ( 72000000UL )
#define configTICK_RATE_HZ                      ( 1000 )   /* 1kHz tick */
#define configMAX_PRIORITIES                    ( 5 )
#define configMINIMAL_STACK_SIZE                ( ( uint16_t ) 128 )  /* 单位:word */
#define configTOTAL_HEAP_SIZE                   ( ( size_t ) ( 8 * 1024 ) )
#define configMAX_TASK_NAME_LEN                 ( 16 )
#define configUSE_TRACE_FACILITY                0
#define configUSE_16_BIT_TICKS                  0     /* 32 位节拍计数，最大延时更长 */
#define configIDLE_SHOULD_YIELD                 1

/* ---------- 同步与通信资源 ---------- */
#define configUSE_MUTEXES                       0
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           0
#define configQUEUE_REGISTRY_SIZE               0
#define configUSE_QUEUE_SETS                    0
#define configUSE_TASK_NOTIFICATIONS            1     /* 任务通知：比信号量更轻量的同步 */
#define configTASK_NOTIFICATION_ARRAY_ENTRIES   1

/* ---------- 软件定时器 ---------- */
#define configUSE_TIMERS                        0
#define configTIMER_TASK_PRIORITY               ( 2 )
#define configTIMER_QUEUE_LENGTH                8
#define configTIMER_TASK_STACK_DEPTH            128

/* ---------- 调试辅助 ---------- */
#define configCHECK_FOR_STACK_OVERFLOW          0     /* 如开启需实现 vApplicationStackOverflowHook */
#define configUSE_MALLOC_FAILED_HOOK            0
#define configASSERT(x)                         if( ( x ) == 0 ) { taskDISABLE_INTERRUPTS(); for( ;; ); }

/* ---------- 内核 API 裁剪（按需包含，节省代码空间） ---------- */
#define INCLUDE_vTaskPrioritySet                1
#define INCLUDE_uxTaskPriorityGet               1
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskGetCurrentTaskHandle       0
#define INCLUDE_eTaskGetState                   0
#define INCLUDE_xSemaphoreGetMutexHolder        0

/* ---------- Cortex-M 中断优先级 ---------- */
#ifdef __NVIC_PRIO_BITS
    #define configPRIO_BITS       __NVIC_PRIO_BITS
#else
    #define configPRIO_BITS       4        /* STM32F103 为 4 位 */
#endif

/* 最低优先级（内核 SysTick / PendSV 使用） */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY          0x0F
/* 可安全调用 FreeRTOS API 的最高中断优先级（数值） */
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY     5

#define configKERNEL_INTERRUPT_PRIORITY \
        ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
        ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )

/* 把 port.c 里的 SVC/PendSV/SysTick 处理函数映射到启动文件里的弱符号名 */
#define vPortSVCHandler        SVC_Handler
#define xPortPendSVHandler     PendSV_Handler
#define xPortSysTickHandler    SysTick_Handler

#endif /* FREERTOS_CONFIG_H */
