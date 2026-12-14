#ifndef __MUSIC_SCORE_H
#define __MUSIC_SCORE_H

#include <stdint.h>

/*
 * 简谱数据结构：一个音符 = 频率(Hz) + 时长(ms)。
 * freq = 0 表示休止符（停顿）。
 *
 * 《Reminder》(The Weeknd) 简化旋律：原曲为 Gm 调、BPM 80，
 * 和弦走向 Gm - Eb - Cm - Eb。这里用蜂鸣器单音勾勒主旋律轮廓，
 * 音高取自 G 小调音阶，节奏做了放慢以便用蜂鸣器也能听清。
 * 想换歌：直接改 music_score.c 里的 melody[] 即可，无需改驱动。
 */
typedef struct
{
    uint16_t freq;   /* 频率 Hz，0 = 休止符 */
    uint16_t ms;     /* 时长 ms */
} MusicNote;

extern const MusicNote melody[];
extern const uint16_t MELODY_LEN;

#endif /* __MUSIC_SCORE_H */
