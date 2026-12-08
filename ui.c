#include "ui.h"
#include "debounce.h"
#include "dens.h"
#include "fonts.h"
#include "platform.h"
#include "ssd1315.h"
#include <stdlib.h>

extern debounce_t btn[3];

bool g_sound_en = false;

// sound_freq_length(1486, 171, 34);

#define PWR9V_DELAY 250

uint8_t work_mode = MODE_IDLE, work_mode_last = MODE_CURE;
uint8_t cure_pwr = 1;
uint32_t energ_cnt = 0;

static uint32_t tmr_unoperate;
static bool sys_off_cnt = 0;

static const char *m2str[] = {"CURE", "cURe", "RING", "---", "OFF", "CHR"};

void ui_init(void)
{
	bool is_chrg = CHRG_IS_CHRG() || CHRG_IS_STBY();
	if(is_chrg == false)
	{
		work_mode = MODE_IDLE;
		PWR_9V(1);
		energ_cnt = PWR9V_DELAY;
	}

	dens_set_level(cure_pwr);
}

#define FB_PULSE_IDLE_THRS 30

#define PERIOD_MIN_MS 10	// Minimum period (highest speed = 100)
#define PERIOD_MAX_MS 10000 // Maximum period (lowest speed = 1)
#define SPEED_MIN 1			// Lowest speed
#define SPEED_MAX 99		// Highest speed

#define PERIOD_RANGE (PERIOD_MAX_MS - PERIOD_MIN_MS)
#define SPEED_RANGE (SPEED_MAX - SPEED_MIN)

// static int32_t period_to_vel(int32_t period)
// {
// 	if(period < 0) return 0;
// 	if(period <= PERIOD_MIN_MS) return SPEED_MAX;
// 	if(period >= PERIOD_MAX_MS) return SPEED_MIN;
// 	return SPEED_MAX - ((period - PERIOD_MIN_MS) * SPEED_RANGE) / PERIOD_RANGE;
// }

void ui_poll(uint32_t diff_ms)
{
	if(dens_fb_pulses > FB_PULSE_IDLE_THRS) tmr_unoperate += diff_ms;

	static uint32_t fb_puls_prev = 0, spd_tmr = 0;
	static int16_t speed = 0;
	if(fb_puls_prev != dens_fb_pulses)
	{
		if(dens_fb_pulses < FB_PULSE_IDLE_THRS && spd_tmr != 0)
		{
			// if(fb_puls_prev > dens_fb_pulses)
			speed = spd_tmr;
		}
		// if(dens_fb_pulses > FB_PULSE_IDLE_THRS) speed = 0;

		fb_puls_prev = dens_fb_pulses;
		spd_tmr = 0;
	}
	spd_tmr += diff_ms;
	if(spd_tmr > PERIOD_MAX_MS) speed = 0;

	if(btn[0].state == BTN_PRESS_SHOT)
	{
		if(work_mode < MODE_IDLE)
		{
			if(++work_mode >= MODE_IDLE) work_mode = MODE_CURE;
		}
	}

	if(btn[0].state == BTN_PRESS_LONG_SHOT || tmr_unoperate > 60000)
	{
		work_mode = MODE_OFF;
		sys_off_cnt = 250;
	}

	if(btn[0].state == 0 && sys_off_cnt)
	{
		sys_off_cnt = sys_off_cnt > diff_ms ? sys_off_cnt - diff_ms : 0;
		if(sys_off_cnt == 0) PWR_FET(0);
	}

	if((btn[0].state == BTN_PRESS_SHOT && btn[2].state == BTN_PRESS) || (btn[2].state == BTN_PRESS_SHOT && btn[0].state == BTN_PRESS))
	{
		g_sound_en = !g_sound_en;
	}

	uint8_t fb_pulses = dens_fb_pulses;
	bool is_chrg = CHRG_IS_CHRG() || CHRG_IS_STBY();
	static bool is_chrg_prev = false;

	if(is_chrg == false)
	{
		if(btn[1].state == BTN_PRESS_SHOT)
		{
			if(++cure_pwr >= 15) cure_pwr = 15;
			dens_set_level(cure_pwr);
		}
		if(btn[2].state == BTN_PRESS_SHOT)
		{
			if(--cure_pwr >= 15) cure_pwr = 0;
			dens_set_level(cure_pwr);
		}
	}

	if(is_chrg && is_chrg_prev == false && work_mode != MODE_OFF)
	{
		work_mode = MODE_CHRG;
		dens_en(false);
		PWR_9V(0);
	}
	if(is_chrg == false && is_chrg_prev && work_mode != MODE_OFF)
	{
		work_mode = MODE_IDLE;
		PWR_9V(1);
		energ_cnt = PWR9V_DELAY;
	}
	is_chrg_prev = is_chrg;

	if(work_mode < MODE_IDLE) work_mode_last = work_mode;

	if(energ_cnt)
	{
		energ_cnt = energ_cnt > diff_ms ? energ_cnt - diff_ms : 0;
		if(energ_cnt == 0) work_mode = work_mode_last;
		if(energ_cnt == 0 && is_chrg == false) dens_en(true);
	}

	static uint16_t spin_bat = 0, spin_bat_lvl = 0;
	spin_bat += diff_ms;
	if(spin_bat >= 250)
	{
		spin_bat = 0;
		if(++spin_bat_lvl > 10) spin_bat_lvl = 0;
	}

	static uint32_t upd_display = 0;
	upd_display += diff_ms;
	if(upd_display >= 150)
	{
		upd_display = 0;
		ssd1315_fill(0);

		static uint8_t bat_lvl = 0;
		if(is_chrg == false)
		{
			ssd1315_string(2, 36, F(font8x8_tiny), false, "%s", m2str[work_mode]); // work mode
			if(cure_pwr < 10)
				ssd1315_string(0, 0, F(font24x32_ubuntu_bold), false, "%d", cure_pwr); // lvl
			else
				ssd1315_string(0, 0, F(font24x32_ubuntu_bold), false, "%c", 'A' + cure_pwr - 10); // lvl

			ssd1315_string(2, 36 + 8, F(font5x8), false, "%ld ", spd_tmr);
			ssd1315_string(22, 22, F(font5x8), false, "%d ", speed);

			if(fb_pulses < 10)
				ssd1315_string(24, 4, F(font8x8_tiny), false, "%d", fb_pulses);
			else
				ssd1315_string(22, 4, F(font5x8), false, "%d", fb_pulses);

			fb_pulses = map_u32(fb_pulses, 0, 10, 0, 100);
			ssd1315_bargraph_v(34, 1, 5, 36, fb_pulses, 2, 2); // sense FB pulse

#define XS 2
#define YS 59
			ssd1315_line_v(XS, YS + 3, 6, true);					// speaker symbol
			ssd1315_line_h(XS, YS + 3, 4, true);					// speaker symbol
			ssd1315_line_h(XS, YS + 8, 4, true);					// speaker symbol
			if(g_sound_en) ssd1315_line_v(XS + 3, YS + 3, 6, true); // speaker symbol
			ssd1315_line_v(XS + 6, YS, 12, true);					// speaker symbol
			ssd1315_line(XS + 4, YS + 9, XS + 6, YS + 11, true);	// speaker symbol
			ssd1315_line(XS + 4, YS + 2, XS + 6, YS, true);			// speaker symbol

			if(g_sound_en == false) ssd1315_line(XS - 1, YS + 11, XS + 9, YS, true); // speaker crossed symbol
			if(g_sound_en == false) ssd1315_line(XS - 1, YS, XS + 9, YS + 11, true); // speaker crossed symbol

			ssd1315_line_h(0, 57, 40, true); // H-line

			bat_lvl = voltage_to_percent(adc_read_vbat()) / 10;
		}
		else
		{
			uint16_t perc = voltage_to_percent(adc_read_vbat());
			uint16_t u_bat = adc_read_vbat();
			if(perc > 99) perc = 99;
			ssd1315_char(-2, 18, '0' + (perc % 100) / 10, F(font24x32_ubuntu_bold), false);
			ssd1315_char(19, 18, '0' + (perc % 10), F(font24x32_ubuntu_bold), false);

			ssd1315_string(2, 5, F(font5x8), false, "%d.%03dV ", u_bat / 1000, u_bat % 1000);

			bat_lvl = spin_bat_lvl;
		}

#undef XS
#undef YS

#define XS 25
#define YS 61

		ssd1315_rect(XS, YS, 12, 7, false, false);
		ssd1315_rect(XS + 11, YS + 1, 3, 5, false, false);

		for(uint32_t i = 0; i < bat_lvl; i++)
		{
			ssd1315_line_v(XS + 1 + i, YS + 1, 5, true); // 0..10
		}
		ssd1315_update();
	}
}