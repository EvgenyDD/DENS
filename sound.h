#ifndef SOUND_H__
#define SOUND_H__

#include <stdint.h>

void sound_init(void);

void sound_pulse(uint16_t duration_us);
void sound_freq(uint16_t frequency_hz, uint16_t duration_us, uint8_t duty_percent);
void sound_freq_length(uint16_t frequency_hz, uint16_t duration_ms, uint8_t duty_percent);
void sound_stop(void);

void TIM14_IRQHandler(void);

#endif // SOUND_H__