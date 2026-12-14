#include "stm32f10x.h"
#include "Buzzer.h"

/*
 * TIM4_CH1 = PB6 (default pin, no remap needed).
 * TIM4 is on APB1; with APB1 prescaler 2 the timer clock is 72 MHz.
 * SystemCoreClock = 72 MHz (SYSCLK_FREQ_72MHz in system_stm32f10x.c).
 */
void Buzzer_Init(void)
{
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_6;      /* PB6 = TIM4_CH1 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    TIM_InternalClockConfig(TIM4);

    TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure;
    TIM_TimeBaseStructInit(&TIM_TimeBaseInitStructure);
    TIM_TimeBaseInitStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInitStructure.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInitStructure.TIM_Prescaler     = 72 - 1;   /* 72MHz / 72 = 1MHz */
    TIM_TimeBaseInitStructure.TIM_Period        = 1000 - 1; /* default 1kHz placeholder */
    TIM_TimeBaseInit(TIM4, &TIM_TimeBaseInitStructure);

    TIM_OCInitTypeDef TIM_OCInitStructure;
    TIM_OCStructInit(&TIM_OCInitStructure);
    TIM_OCInitStructure.TIM_OCMode      = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_OCPolarity  = TIM_OCPolarity_High;
    TIM_OCInitStructure.TIM_Pulse       = 500;              /* 50% duty placeholder */
    TIM_OC1Init(TIM4, &TIM_OCInitStructure);

    TIM_OC1PreloadConfig(TIM4, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM4, ENABLE);

    TIM_Cmd(TIM4, ENABLE);

    TIM_SetCompare1(TIM4, 0);   /* start muted */
}

/*
 * Play one tone. ARR = 1MHz / freq gives the note frequency;
 * CCR = ARR/2 keeps a 50% duty square wave (max volume on passive buzzer).
 */
void Buzzer_Play(uint16_t freq)
{
    uint32_t arr;

    if (freq == 0)
    {
        TIM_SetCompare1(TIM4, 0);   /* mute */
        return;
    }

    arr = 1000000UL / freq;
    if (arr < 2)
    {
        arr = 2;
    }

    TIM_SetAutoreload(TIM4, (uint16_t)(arr - 1));
    TIM_SetCompare1(TIM4, (uint16_t)(arr / 2));
}

void Buzzer_Stop(void)
{
    TIM_SetCompare1(TIM4, 0);
}
