#ifndef DENS_H__
#define DENS_H__

#include <stdbool.h>
#include <stdint.h>

#define DENS_PULSE_CNT (TIM1->CNT)

enum
{
	MODE_CURE = 0,
	MODE_RING,
	MODE_IDLE,
	MODE_OFF,  // ready to power off
	MODE_CHRG, // tp4056 charging
};

void dens_init(void);
void dens_en(bool en);
void dens_set_mode(uint8_t mode);
void dens_set_level(uint16_t level);

void TIM16_IRQHandler(void);

extern volatile uint32_t dens_fb_pulses;

#endif // DENS_H__