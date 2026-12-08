#include "debounce.h"
#include "dens.h"
#include "fonts.h"
#include "platform.h"
#include "prof.h"
#include "sound.h"
#include "ssd1315.h"
#include "ui.h"

debounce_t btn[3];

volatile uint32_t system_time_ms = 0;

void delay_ms(volatile uint32_t delay_ms)
{
	volatile uint32_t start = 0;
	int32_t mark_prev = 0;
	prof_mark(&mark_prev);
	const uint32_t time_limit = delay_ms * SYSTICK_IN_MS;
	for(;;)
	{
		start += (uint32_t)prof_mark(&mark_prev);
		if(start >= time_limit) return;
	}
}

int main(void)
{
	prof_init();

	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA | RCC_AHBPeriph_GPIOB, ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1 | RCC_APB2Periph_TIM16, ENABLE);
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM14, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure = {0};
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_5 | GPIO_Pin_7 | GPIO_Pin_10; // BTN0, BTN1, nSTBY, nCHRG
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1; // BTN2
	GPIO_Init(GPIOB, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_3; // 9V EN, PWR FET
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1; // ADC CH1 - Vbat
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AN;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_4 /*| GPIO_Pin_6 */ | GPIO_Pin_9; // TIM14 CH1 - buzzer | TIM16 CH1 - TRANS PULSE | TIM1 CH2 - TRANS SENS PULSE
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_PinAFConfig(GPIOA, GPIO_PinSource4, GPIO_AF_4);
	// GPIO_PinAFConfig(GPIOA, GPIO_PinSource6, GPIO_AF_2);
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_2);

	PWR_FET(1);
	PWR_9V(0);

	debounce_init(&btn[0], 1500);
	debounce_init(&btn[1], 1500);
	debounce_init(&btn[2], 1500);

	dens_init();
	sound_init();
	ssd1315_init();
	adc_init();

	ui_init();

	static int32_t prev_systick = 0;
	prof_mark(&prev_systick);
	while(1)
	{
		uint32_t time_diff_systick = (uint32_t)prof_mark(&prev_systick);

		static uint32_t remain_systick_us_prev = 0, remain_systick_ms_prev = 0;
		uint32_t diff_us = (time_diff_systick + remain_systick_us_prev) / (SYSTICK_IN_US);
		remain_systick_us_prev = (time_diff_systick + remain_systick_us_prev) % SYSTICK_IN_US;
		(void)diff_us;

		uint32_t diff_ms = (time_diff_systick + remain_systick_ms_prev) / (SYSTICK_IN_MS);
		remain_systick_ms_prev = (time_diff_systick + remain_systick_ms_prev) % SYSTICK_IN_MS;

		system_time_ms += diff_ms;

		debounce_update(&btn[0], !(GPIOA->IDR & GPIO_Pin_0), diff_ms);
		debounce_update(&btn[1], !(GPIOA->IDR & GPIO_Pin_5), diff_ms);
		debounce_update(&btn[2], !(GPIOB->IDR & GPIO_Pin_1), diff_ms);

		ui_poll(diff_ms);
	}
}