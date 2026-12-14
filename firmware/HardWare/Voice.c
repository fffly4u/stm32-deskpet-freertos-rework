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

void Voice_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);//开启GPIOA时钟
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1,ENABLE);//开启串口时钟
	//语音
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_AF_PP;//复用推挽输出模式
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_9;//默认PA9是USART1_TX的复用
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOA,&GPIO_InitStructure);
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_IPU;//复用上拉输入模式
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_10;//默认PA9是USART1_RX的复用
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOA,&GPIO_InitStructure);
	
	USART_InitTypeDef UASRT_InitStructure;//USART初始化
	UASRT_InitStructure.USART_BaudRate=9600;//波特率9600
	UASRT_InitStructure.USART_HardwareFlowControl=USART_HardwareFlowControl_None;//不需要硬件流控制
	UASRT_InitStructure.USART_Mode=USART_Mode_Rx|USART_Mode_Tx;//接受与发送均打开
	UASRT_InitStructure.USART_Parity=USART_Parity_No;//不需要奇偶校验
	UASRT_InitStructure.USART_StopBits=USART_StopBits_1;//停止位为1
	UASRT_InitStructure.USART_WordLength=USART_WordLength_8b;//字长8位
	USART_Init(USART1,&UASRT_InitStructure);
	
	USART_ITConfig(USART1,USART_IT_RXNE,ENABLE);//语音接收中断配置，也就是如果接送到消息就直接中断

	//中断
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);// Group4: 4-bit preemption priority (FreeRTOS)
	//语音中断配置
	NVIC_InitTypeDef NVIC_InitStructure;
	NVIC_InitStructure.NVIC_IRQChannel=USART1_IRQn;//特定的通道
	NVIC_InitStructure.NVIC_IRQChannelCmd=ENABLE;//通道使能
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=6;// >=5, safe to call FromISR APIs
	NVIC_InitStructure.NVIC_IRQChannelSubPriority=0;//响应优先级为1
	NVIC_Init(&NVIC_InitStructure);
	
	USART_Cmd(USART1,ENABLE);//USART1使能打开
}

void USART1_IRQHandler(void)
{
	BaseType_t xHigherPriorityTaskWoken = pdFALSE;
	CmdMsg_t msg;

	if(USART_GetITStatus(USART1,USART_IT_RXNE)==SET)//如果接收到
	{
		/* 裸机版：这里直接改全局变量并调用 PetAction_Judgmengt()。
		   FreeRTOS 版：用带 FromISR 后缀的安全 API 投递到队列，
		   保证中断服务例程短小、可重入、响应迅速。 */
		msg.cmd = (uint8_t)USART_ReceiveData(USART1);
		msg.src = CMD_SRC_VOICE;
		xQueueSendFromISR(g_cmdQueue, &msg, &xHigherPriorityTaskWoken);

		USART_ClearITPendingBit(USART1,USART_IT_RXNE);

		portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
	}
}
