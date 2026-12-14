#include "stm32f10x.h"                  // Device header
#include "PWM.h"
#include "PetAction.h"
#include "Face_Config.h"
#include "Variable.h"
/* FreeRTOS 改造新增：中断里只投递消息，业务逻辑交给任务 */
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"
#include "freertos_tasks.h"

void BlueTooth_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB,ENABLE);//开启GPIOB时钟
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3,ENABLE);//开启串口时钟

	//蓝牙
		GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_AF_PP;//复用推挽输出模式
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_10;//默认PB10是USART3_TX的复用
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOB,&GPIO_InitStructure);
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_IPU;//复用上拉输入模式
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_11;//默认PB11是USART3_RX的复用
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOB,&GPIO_InitStructure);
	
	USART_InitTypeDef UASRT_InitStructure;//USART初始化
	UASRT_InitStructure.USART_BaudRate=115200;//波特率9600
	UASRT_InitStructure.USART_HardwareFlowControl=USART_HardwareFlowControl_None;//不需要硬件流控制
	UASRT_InitStructure.USART_Mode=USART_Mode_Rx|USART_Mode_Tx;//接受与发送均打开
	UASRT_InitStructure.USART_Parity=USART_Parity_No;//不需要奇偶校验
	UASRT_InitStructure.USART_StopBits=USART_StopBits_1;//停止位为1
	UASRT_InitStructure.USART_WordLength=USART_WordLength_8b;//字长8位
	USART_Init(USART3,&UASRT_InitStructure);
		
	USART_ITConfig(USART3,USART_IT_RXNE,ENABLE);//蓝牙接收中断配置，也就是如果接送到消息就直接中断
	
	//中断
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4)/* FreeRTOS:4位抢占优先级 */;//分组2

  //蓝牙中断配置
	NVIC_InitTypeDef NVIC_InitStructure;
	NVIC_InitStructure.NVIC_IRQChannel=USART3_IRQn;//特定的通道
	NVIC_InitStructure.NVIC_IRQChannelCmd=ENABLE;//通道使能
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=6/*>=5,可安全调用FromISR*/;//抢占式优先级为2
	NVIC_InitStructure.NVIC_IRQChannelSubPriority=0;//响应优先级为2
	NVIC_Init(&NVIC_InitStructure);
	
	USART_Cmd(USART3,ENABLE);//USART3使能打开
}

void USART3_IRQHandler(void)
{
	BaseType_t xHigherPriorityTaskWoken = pdFALSE;
	CmdMsg_t msg;

	if(USART_GetITStatus(USART3,USART_IT_RXNE)==SET)//如果接收到
	{
		/* 裸机版：这里直接改全局变量并调用 PetAction_Judgmengt()，
		   在中断里做了大量工作。FreeRTOS 版：中断只做「投递消息」，
		   把指令字节连同来源塞进队列立刻退出，解析交给高优先级任务。 */
		msg.cmd = (uint8_t)USART_ReceiveData(USART3);
		msg.src = CMD_SRC_BT;
		xQueueSendFromISR(g_cmdQueue, &msg, &xHigherPriorityTaskWoken);

		USART_ClearITPendingBit(USART3,USART_IT_RXNE);

		/* 若唤醒了更高优先级的解析任务，在中断退出处请求一次上下文切换 */
		portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
	}
}
