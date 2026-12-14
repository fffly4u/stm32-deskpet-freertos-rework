#ifndef __BUZZER_H
#define __BUZZER_H

#include "stm32f10x.h"

/*
 * Passive buzzer driver driven by TIM4_CH1 (PB6).
 * PSC = 72-1 -> 1 MHz counter clock; each note sets ARR = 1MHz / freq,
 * CCR = ARR/2 (50% duty square wave = loudest for passive buzzer).
 *
 * Wiring: PB6 -> buzzer (+) -> buzzer(-) -> GND.
 * Use a PASSIVE buzzer (no built-in oscillator). An active buzzer only
 * beeps at one fixed tone and cannot play notes.
 */

void Buzzer_Init(void);
void Buzzer_Play(uint16_t freq);   /* freq in Hz; 0 = mute (rest) */
void Buzzer_Stop(void);

/* Note frequencies (Hz), equal temperament, A4 = 440 */
#define N_C4   262
#define N_D4   294
#define N_E4   330
#define N_F4   349
#define N_G4   392
#define N_A4   440
#define N_BB4  466
#define N_B4   494
#define N_EB4  311
#define N_C5   523
#define N_D5   587
#define N_E5   659
#define N_F5   698
#define N_G5   784
#define N_A5   880
#define N_BB5  932
#define N_EB5  622
#define N_REST 0    /* rest / silence */

#endif /* __BUZZER_H */
