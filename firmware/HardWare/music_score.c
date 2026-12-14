#include "music_score.h"
#include "Buzzer.h"

/*
 * 《Reminder》主旋律的蜂鸣器简化版（Gm 调）。
 * 用 G 小调音阶 + 原曲和弦骨架 Gm-Eb-Cm-Eb 编排，节奏放慢便于辨识。
 * 每个 {频率, 时长ms} 是一个音符；N_REST 为停顿。
 * 换歌只需替换本数组，并用 Buzzer.h 里的音名宏（N_C4~N_BB5）。
 */
const MusicNote melody[] =
{
    /* 动机：Gm 上行 G-Bb-D，标志性 "remind you" 钩子 */
    {N_G4,  240}, {N_BB4, 240}, {N_D5,  480}, {N_D5,  240}, {N_BB4, 240},
    {N_G4,  480}, {N_REST,160},

    /* Gm：低音区铺陈 */
    {N_G4,  240}, {N_BB4, 240}, {N_D5,  240}, {N_BB4, 240},
    {N_G4,  240}, {N_F5,  240}, {N_D5,  480}, {N_REST,160},

    /* Eb 和弦色彩 */
    {N_EB5, 240}, {N_D5,  240}, {N_BB4, 240}, {N_G4,  480}, {N_REST,160},
    {N_BB4, 240}, {N_EB5, 240},

    /* Cm 和弦 */
    {N_C5,  240}, {N_EB5, 240}, {N_G5,  480}, {N_EB5, 240},
    {N_C5,  240}, {N_BB4, 480}, {N_REST,160},

    /* 回到 Gm，收尾 */
    {N_G4,  240}, {N_BB4, 240}, {N_D5,  240}, {N_BB4, 240},
    {N_G4,  240}, {N_REST,160}, {N_G4,  720}, {N_REST,480}
};

const uint16_t MELODY_LEN = sizeof(melody) / sizeof(melody[0]);
