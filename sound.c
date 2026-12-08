#include "sound.h"
#include "platform.h"

volatile uint16_t pwm_duration_counter = 0; //  duration tracking

void sound_init(void)
{
	TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
	TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
	TIM_TimeBaseStructure.TIM_ClockDivision = 0;
	TIM_TimeBaseStructure.TIM_RepetitionCounter = 0;
	TIM_TimeBaseStructure.TIM_Prescaler = 0;
	TIM_TimeBaseStructure.TIM_Period = 0xFFFF;
	TIM_TimeBaseInit(TIM14, &TIM_TimeBaseStructure);

	TIM_OCInitTypeDef TIM_OCInitStructure;
	TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_Timing;
	TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Disable;
	TIM_OCInitStructure.TIM_Pulse = 0;
	TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;
	TIM_OC1Init(TIM14, &TIM_OCInitStructure);

	TIM_Cmd(TIM14, DISABLE);
}

void sound_pulse(uint16_t duration_us)
{
	TIM_Cmd(TIM14, DISABLE);

	TIM14->PSC = 48 - 1;
	TIM14->ARR = duration_us * 2;
	TIM14->CCR1 = duration_us; // 50%

	TIM14->CR1 |= TIM_CR1_OPM;	// OPM
	TIM14->CR1 &= ~TIM_CR1_DIR; // up

	TIM14->CCMR1 &= ~TIM_CCMR1_OC1M;
	TIM14->CCMR1 |= TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1; // PWM Mode 2 (0b110), act when CNT < CCR
	TIM14->CCMR1 |= TIM_CCMR1_OC1PE;
	TIM14->CNT = 0;
	TIM14->CR1 |= TIM_CR1_ARPE;

	TIM14->CCER |= TIM_CCER_CC1E;  // en CCR1 out
	TIM14->CCER &= ~TIM_CCER_CC1P; // act high

	TIM14->EGR |= TIM_EGR_UG;
	TIM_Cmd(TIM14, ENABLE);
}

// Prescaler (PSC) = 48 - 1 (Divide 48MHz to 1MHz for easy math)
// Period (ARR) = Frequency_Hz / 1,000,000 (e.g., 1000Hz = 1000 ticks)
// Pulse (CCR) = DutyCycle * Period
void sound_freq(uint16_t frequency_hz, uint16_t duration_us, uint8_t duty_percent)
{
	uint16_t prescaler = 48 - 1;
	uint32_t period_ticks = 1000000 / frequency_hz;

	if(period_ticks < 1) period_ticks = 1;
	if(period_ticks > 65535) period_ticks = 65535;

	uint16_t pulse_ticks = (uint16_t)((uint32_t)period_ticks * duty_percent / 100);

	TIM_Cmd(TIM14, DISABLE);
	TIM14->PSC = prescaler;
	TIM14->ARR = period_ticks;
	TIM14->CCR1 = pulse_ticks;

	TIM14->CR1 &= ~TIM_CR1_OPM; // dis OPM

	TIM14->CCMR1 &= ~TIM_CCMR1_OC1M;
	TIM14->CCMR1 |= TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1; // PWM Mode 1 (0b110)
	TIM14->CCMR1 |= TIM_CCMR1_OC1PE;

	TIM14->CCER |= TIM_CCER_CC1E;  // en CCR1 out
	TIM14->CCER &= ~TIM_CCER_CC1P; // act high

	TIM14->CR1 |= TIM_CR1_ARPE;
	TIM14->EGR |= TIM_EGR_UG;

	TIM_Cmd(TIM14, ENABLE);
}

void sound_freq_length(uint16_t frequency_hz, uint16_t duration_ms, uint8_t duty_percent)
{
	uint16_t prescaler = 48 - 1;
	uint16_t period_ticks = 1000000 / frequency_hz;
	uint16_t pulse_ticks = (uint16_t)((uint32_t)period_ticks * duty_percent / 100);

	TIM_Cmd(TIM14, DISABLE);

	TIM14->PSC = prescaler;
	TIM14->ARR = period_ticks;
	TIM14->CCR1 = pulse_ticks;

	TIM14->CR1 &= ~TIM_CR1_OPM;
	TIM14->CCMR1 &= ~TIM_CCMR1_OC1M;
	TIM14->CCMR1 |= TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1;
	TIM14->CCMR1 |= TIM_CCMR1_OC1PE;
	TIM14->CCER |= TIM_CCER_CC1E;
	TIM14->CR1 |= TIM_CR1_ARPE;

	pwm_duration_counter = (uint32_t)duration_ms * frequency_hz / 1000;

	TIM14->DIER |= TIM_DIER_UIE; // Enable update interrupt
	NVIC_EnableIRQ(TIM14_IRQn);

	TIM14->EGR |= TIM_EGR_UG;
	TIM_Cmd(TIM14, ENABLE);
}

void TIM14_IRQHandler(void)
{
	if(TIM_GetITStatus(TIM14, TIM_IT_Update))
	{
		TIM_ClearITPendingBit(TIM14, TIM_IT_Update);
		if(pwm_duration_counter > 0)
		{
			pwm_duration_counter--;
			if(pwm_duration_counter == 0) sound_stop();
		}
	}
}

void sound_stop(void)
{
	TIM_Cmd(TIM14, DISABLE);
	TIM14->CCER &= ~TIM_CCER_CC1E; // dis out
	// GPIOA->MODER &= ~GPIO_MODER_MODER4; // hi-z
	TIM_ClearITPendingBit(TIM14, TIM_IT_Update);
	TIM14->DIER &= ~TIM_DIER_UIE; // Disable update interrupt
}

#if 0
// Generate a single 1ms beep (One Pulse Mode)
    TIM14_OnePulse_us(1000);
    while(TIM14->CR1 & TIM_CR1_CEN); // Wait for pulse to finish
    
    // Delay
    for(uint32_t i = 0; i < 500000; i++);
    
    // Generate continuous 440Hz tone (A4 note) for 500ms
    TIM14_PWM_PlayTone(440, 500, 50);
    
    // Or just start continuous PWM
    TIM14_PWM_Start(1000, 0, 30);  // 1kHz, 30% duty, infinite
    for(uint32_t i = 0; i < 2000000; i++);
    TIM14_PWM_Stop();
#endif