#include "fonts.h"
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

uint16_t fill_buf[480 * 320];
char buf_print[2048];
uint16_t *fb = NULL;
uint16_t xs = 0, ys = 0;

#define WHITE 0xFFFF
#define BLACK 0x0000

#define FG_COLOR WHITE
#define BG_COLOR BLACK

static void lcd_char(uint16_t x, uint16_t y, const char c, const uint8_t *font, uint32_t font_sz, bool invert)
{
	uint32_t num_ch = 0;
	if(font[3] == 0 || font[3] == 1) num_ch = (font_sz - 4) / font[0] / (font[1] / 8 + (font[1] % 8 ? 1 : 0));
	if(font[3] == 2 || font[3] == 3) num_ch = (font_sz - 4) / font[1] / (font[0] / 8 + (font[0] % 8 ? 1 : 0));

	uint16_t color_fg = invert ? BG_COLOR : FG_COLOR;
	uint16_t color_bg = invert ? FG_COLOR : BG_COLOR;

	if(font[3] == 2)
	{
		if(x + font[0] >= xs || y + font[1] >= ys) return;
		if((uint32_t)c >= font[2] + num_ch) return;
		if(c < font[2]) return;
		uint32_t ch_offset = 4 + (c - font[2]) * font[1] * (font[0] / 8 + (font[0] % 8 ? 1 : 0));

		for(uint16_t row = 0; row < font[1]; row++)
		{
			for(uint16_t col = 0; col < font[0]; col++)
			{
				fill_buf[row * font[0] + col] = (font[ch_offset] & (0x80 >> (col % 8)))
													? color_fg
													: color_bg;
				if(col % 8 == 7) ch_offset++;
			}
			if(font[0] % 8) ch_offset++;
		}

		for(uint16_t _y = 0; _y < font[1]; _y++)
		{
			for(uint16_t _x = 0; _x < font[0]; _x++)
			{
				fb[(y + _y) * xs + _x + x] = fill_buf[(font[1] - 1 - _y) * font[0] + _x];
			}
		}
	}
	else
	{
		if(x + font[0] >= xs || y + font[1] >= ys) return;

		if((uint32_t)c >= font[2] + num_ch) return;
		if(c < font[2]) return;
		uint32_t ch_offset = 4 + (uint32_t)((c - font[2]) * ((uint32_t)((font[0]) < 8
																			? font[0] * ((font[1] + 7) / 8)
																			: (font[0] * font[1] + 7) / 8)));

		if(font[3] == 3)
		{
			for(uint16_t row = 0; row < font[1]; row++)
			{
				for(uint8_t k = 0; k < font[0] / 8; k++)
				{
					uint8_t frame = font[ch_offset++];
					for(uint8_t i = 0; i < 8; i++)
					{
						fill_buf[font[0] * row + k * 8 + 7 - i] = (frame & (1 << i))
																	  ? color_fg
																	  : color_bg;
					}
				}
			}
		}
		else
		{
			for(int8_t row = font[1] - 1; row >= 0; row--)
			{
				for(uint16_t col = 0; col < font[0]; col++)
				{
					int a = font[3] == 1 ? row : font[1] - 1 - row;
					fill_buf[font[0] * a + col] = (font[ch_offset + col] & (1 << row))
													  ? color_fg
													  : color_bg;
				}
			}
		}

		for(uint16_t _y = 0; _y < font[1]; _y++)
		{
			for(uint16_t _x = 0; _x < font[0]; _x++)
			{
				fb[(y + _y) * xs + _x + x] = fill_buf[(font[1] - 1 - _y) * font[0] + _x];
			}
		}
	}
}

static void lcd_string(uint16_t x, uint16_t y, const uint8_t *font, uint32_t font_sz, bool invert, const char *format, ...) __attribute__((format(gnu_printf, 6, 7)));
static void lcd_string(uint16_t x, uint16_t y, const uint8_t *font, uint32_t font_sz, bool invert, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(buf_print, sizeof(buf_print), format, args);
	va_end(args);
	for(char *it = buf_print; *it; it++)
	{
		lcd_char(x, y, *it, font, font_sz, invert);
		x += font[0] + 1;
	}
}

static void lcd_fill(uint8_t pattern)
{
	for(uint32_t i = 0; i < xs * ys; i++)
		fb[i] = pattern ? FG_COLOR : BG_COLOR;
}

static void lcd_pixel(uint16_t x, uint16_t y, bool en)
{
	if(x >= xs || y >= ys) return;
	fb[y * xs + x] = en ? FG_COLOR : BG_COLOR;
}

static void lcd_line_h(int16_t x, int16_t y, int16_t l, bool filled)
{
	for(uint16_t _x = 0; _x < l; _x++)
		lcd_pixel(x + _x, y, filled);
}

static void lcd_line_v(int16_t x, int16_t y, int16_t l, bool filled)
{
	for(uint16_t _y = 0; _y < l; _y++)
		lcd_pixel(x, y + _y, filled);
}

static void lcd_rect(int16_t x, int16_t y, int16_t w, int16_t h, bool fill, bool invert)
{
	if(w == 0 || h == 0) return;
	if(fill)
	{
		for(uint16_t _x = 0; _x < w; _x++)
			for(uint16_t _y = 0; _y < h; _y++)
				lcd_pixel(x + _x, y + _y, !invert);
	}
	else
	{
		lcd_line_h(x, y, w, !invert);
		lcd_line_h(x, y + h - 1, w, !invert);
		lcd_line_v(x, y, h, !invert);
		lcd_line_v(x + w - 1, y, h, !invert);
	}
}

static void lcd_bargraph_v(uint16_t x,
						   uint16_t y,
						   uint16_t w,
						   uint16_t h,
						   int val,
						   uint16_t strip,
						   uint16_t hole)
{
	val = val < 0 ? 0 : (val > 100 ? 100 : val);
	int num_bar = (val * h) / (strip + hole) / 100;
	uint16_t py = y;
	for(int i = 0; i < num_bar; i++)
	{
		lcd_rect(x, py, w, strip, true, false);
		py += strip;
		lcd_rect(x, py, w, hole, true, true);
		py += hole;
	}
	if(py < y) lcd_rect(x, y, w, y - py, true, false);
}

static void lcd_bargraph_h(uint16_t x,
						   uint16_t y,
						   uint16_t w,
						   uint16_t h,
						   float val,
						   uint16_t strip,
						   uint16_t hole,
						   bool filled)
{
	val = val < 0 ? 0 : (val > 1 ? 1 : val);
	int num_bar = (val * (float)w) / (strip + hole);
	uint16_t px = x;
	for(int i = 0; i < num_bar; i++)
	{
		lcd_rect(px, y, strip, h, filled, false);
		px += strip;
		lcd_rect(px, y, hole, h, true, false);
		px += hole;
	}
	if(px < x) lcd_rect(px, y, x - px, h, true, false);
}

static void lcd_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, bool en)
{
	int16_t dx = abs(x1 - x0);
	int16_t dy = -abs(y1 - y0);
	int16_t sx = x0 < x1 ? 1 : -1;
	int16_t sy = y0 < y1 ? 1 : -1;
	int16_t err = dx + dy;

	while(1)
	{
		lcd_pixel(x0, y0, en);
		if(x0 == x1 && y0 == y1) break;
		int16_t e2 = 2 * err;
		if(e2 >= dy)
		{
			err += dy;
			x0 += sx;
		}
		if(e2 <= dx)
		{
			err += dx;
			y0 += sy;
		}
	}
}

void make_ui_array(uint16_t *array, uint16_t lcd_w, uint16_t lcd_h, uint32_t diff_ms)
{
	fb = array;
	xs = lcd_w;
	ys = lcd_h;

	lcd_fill(0);

	static uint32_t p = 0, dir = 0;
	p += diff_ms;
	if(p >= 1000)
	{
		p = 0;
		dir++;
	}

	static uint8_t bat_lvl = 0;
	if(1)
	{
		const char *m2str[] = {"CURE", "RING", "cure"};
		lcd_string(2, 36, F(font8x8_tiny), false, "%s", m2str[dir % 3]);

		lcd_string(0, 0, F(font24x32_ubuntu_bold), false, "%d", dir % 10); // lvl

		int e = (dir % 10) * 10;

		
		uint8_t speed = 25;
		lcd_string(22, 22, F(font5x8), false, "%d ", speed);
		
		uint8_t pulses = 18;
		if(pulses < 10)
		lcd_string(24, 4, F(font8x8_tiny), false, "%d", pulses);
		else
		lcd_string(22, 4, F(font5x8), false, "%d", pulses);

		lcd_bargraph_v(34, 1, 5, 36, e, 2, 2);

#define XS 2
#define YS 59
		lcd_line_v(XS, YS + 3, 6, true);
		lcd_line_h(XS, YS + 3, 4, true);
		lcd_line_h(XS, YS + 8, 4, true);

		if((dir & 1) == 0) lcd_line_v(XS + 3, YS + 3, 6, true);

		lcd_line_v(XS + 6, YS, 12, true);
		lcd_line(XS + 4, YS + 9, XS + 6, YS + 11, true);
		lcd_line(XS + 4, YS + 2, XS + 6, YS, true);

		if(dir & 1) lcd_line(XS - 1, YS + 11, XS + 9, YS, true);
		if(dir & 1) lcd_line(XS - 1, YS, XS + 9, YS + 11, true);

		lcd_line_h(0, 57, 40, true);
		bat_lvl = 2;
	}
	else
	{
		uint16_t volt = 3052;
		static uint16_t perc = 0;
		perc += 1;
		if(perc > 101) perc = 0;
		perc = 2;
		lcd_string(perc < 100 ? (perc < 10 ? 13 : 8) : 2, 34, F(font8x8_tiny), false, "%d%% ", perc);
		lcd_string(2, 10, F(font5x8), false, "%d.%03dV ", volt / 1000, volt % 1000);

		static uint16_t spin_bat = 0;
		spin_bat += diff_ms;
		if(spin_bat >= 250)
		{
			spin_bat = 0;
			if(++bat_lvl > 10) bat_lvl = 0;
		}
	}

#undef XS
#undef YS

#define XS 25
#define YS 61

	lcd_rect(XS, YS, 12, 7, false, false);
	lcd_rect(XS + 11, YS + 1, 3, 5, false, false);

	for(uint32_t i = 0; i < bat_lvl; i++)
		lcd_line_v(XS + 1 + i, YS + 1, 5, true); // 0..10
}