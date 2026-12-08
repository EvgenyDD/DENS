#include "dens.h"
#include "platform.h"
#include "sound.h"

extern bool g_sound_en;

volatile uint32_t dens_fb_pulses = 0;

static bool pwm_enabled = false;
static uint8_t op_mode = MODE_CURE;

static uint32_t pulse_cnt = 0;

void dens_init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9; // TIM16 CH1 - DRV | TIM1 CH2 - RX
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_SetBits(GPIOA, GPIO_Pin_6);

	TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure = {0};
	TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
	TIM_TimeBaseStructure.TIM_ClockDivision = 0;
	TIM_TimeBaseStructure.TIM_RepetitionCounter = 0;
	TIM_TimeBaseStructure.TIM_Prescaler = 48 - 1;
	TIM_TimeBaseStructure.TIM_Period = 10638 - 1; // 94 Hz
	TIM_TimeBaseInit(TIM16, &TIM_TimeBaseStructure);
	// min: 34.63uS 94Hz     10.64ms 0,00325522  34/21276
	// max: 215.us  92.43 Hz 10.82ms 0,02021    215/21276

	TIM_OCInitTypeDef TIM_OCInitStructure = {0};
	TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
	TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
	TIM_OCInitStructure.TIM_Pulse = 80;
	// TIM_OCInitStructure.TIM_Pulse = 34;
	// TIM_OCInitStructure.TIM_Pulse = 215;
	TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_Low;
	TIM_OC1Init(TIM16, &TIM_OCInitStructure);
	TIM_OC1PreloadConfig(TIM16, TIM_OCPreload_Enable);

	TIM_ITConfig(TIM16, TIM_IT_Update, ENABLE);

	NVIC_InitTypeDef NVIC_InitStructure;
	NVIC_InitStructure.NVIC_IRQChannel = TIM16_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPriority = 1;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&NVIC_InitStructure);

	TIM_TimeBaseStructure.TIM_Prescaler = 0;
	TIM_TimeBaseStructure.TIM_Period = 0xFFFF;
	TIM_TimeBaseInit(TIM1, &TIM_TimeBaseStructure);

	TIM_ICInitTypeDef TIM_ICInitStructure;
	TIM_ICInitStructure.TIM_Channel = TIM_Channel_2;
	TIM_ICInitStructure.TIM_ICPolarity = TIM_ICPolarity_Rising;
	TIM_ICInitStructure.TIM_ICSelection = TIM_ICSelection_DirectTI;
	TIM_ICInitStructure.TIM_ICPrescaler = 0;
	TIM_ICInitStructure.TIM_ICFilter = 0;
	TIM_ICInit(TIM1, &TIM_ICInitStructure);

	TIM_SelectSlaveMode(TIM1, TIM_SlaveMode_External1);
	TIM_SelectInputTrigger(TIM1, TIM_TS_TI2FP2);

	TIM_Cmd(TIM1, ENABLE);
	DENS_PULSE_CNT = 0;
}

void TIM16_IRQHandler(void) // DRV upd
{
	if(TIM_GetITStatus(TIM16, TIM_IT_Update) != RESET)
	{
		TIM_ClearITPendingBit(TIM16, TIM_IT_Update);
		dens_fb_pulses = DENS_PULSE_CNT;
		DENS_PULSE_CNT = 0;
		if(g_sound_en) sound_pulse(168);
	}
}

void dens_en(bool en)
{
	if(en)
	{
		if(pwm_enabled == false)
		{
			GPIO_InitTypeDef GPIO_InitStructure;
			GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6; // DRV
			GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
			GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
			GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
			GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
			GPIO_Init(GPIOA, &GPIO_InitStructure);

			GPIO_PinAFConfig(GPIOA, GPIO_PinSource6, GPIO_AF_5);
			TIM_CtrlPWMOutputs(TIM16, ENABLE);

			TIM_SetCounter(TIM16, 0);
			TIM_ClearITPendingBit(TIM16, TIM_IT_Update);

			TIM_ITConfig(TIM16, TIM_IT_Update, ENABLE);

			TIM_Cmd(TIM16, ENABLE);
			pwm_enabled = true;
		}
	}
	else
	{
		if(pwm_enabled)
		{
			TIM_ITConfig(TIM16, TIM_IT_Update, DISABLE);
			TIM_Cmd(TIM16, DISABLE);

			GPIO_InitTypeDef GPIO_InitStructure;
			GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
			GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
			GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
			GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
			GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
			GPIO_Init(GPIOA, &GPIO_InitStructure);

			GPIO_SetBits(GPIOA, GPIO_Pin_6);
			pwm_enabled = false;
		}
	}
}

void dens_set_level(uint16_t level) // set level of 'pain'
{
	if(level > 16) level = 16;
	TIM16->CCR1 = map_u32(level, 0, 16, 15, 100);

	// min: 34.63uS 94Hz     10.64ms 0,00325522  34/21276
	// max: 215.us  92.43 Hz 10.82ms 0,02021    215/21276
}

void dens_set_mode(uint8_t mode)
{
	if(mode > MODE_RING) return;
	if(op_mode != mode)
	{
		dens_en(false);
		pulse_cnt = 0;
	}
	op_mode = mode;
}