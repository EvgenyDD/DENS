#ifndef UI_H__
#define UI_H__

#include <stdint.h>

static inline uint8_t voltage_to_percent(uint16_t mv)
{
	const uint16_t voltage_table[] = {4200, 4100, 4000, 3900, 3800, 3700, 3600, 3500, 3400, 3300, 3200, 3100, 3000};
	const uint8_t percent_table[] = {100, 95, 90, 80, 70, 58, 45, 32, 20, 12, 6, 2, 0};

	if(mv >= voltage_table[0]) return 100;
	if(mv <= voltage_table[sizeof(voltage_table) / sizeof(voltage_table[0]) - 1]) return 0;

	for(uint8_t i = 0; i < sizeof(voltage_table) / sizeof(voltage_table[0]) - 1; i++)
	{
		if(mv >= voltage_table[i + 1] && mv <= voltage_table[i])
		{
			uint16_t v_range = voltage_table[i] - voltage_table[i + 1];
			uint8_t p_range = percent_table[i] - percent_table[i + 1];
			uint16_t v_offset = voltage_table[i] - mv;

			return percent_table[i] - (v_offset * p_range / v_range);
		}
	}
	return 0;
}

void ui_init(void);
void ui_poll(uint32_t diff_ms);

#endif // UI_H__