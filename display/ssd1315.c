#include "ssd1315.h"
#include "fonts.h"
#include "platform.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 0.42" 0.42 Inch White OLED Display LCD Module 72X40 Serial Screen White Color I2C IIC/SPI Interface SSD1315 40*72

#define I2C_TIMEOUT 0xFFF
#define MAX_NBYTE_SIZE 0xFF

#define SSD1315_ADDR (0x3C << 1)
#define GENERAL_CALL_RESET 0x06

static uint8_t buffer[1 + 128 * 8] = {0x40};
static char buf_print[255];

// clang-format off
static uint8_t init_seq[] = {
	0x00,			  // Send commands
	0xAE,			  // Set Display ON/OFF - AE=OFF, AF=ON
	0xD5, 0xf0,		  // Set display clock divide ratio/oscillator frequency, set divide ratio
	0xA8, 40 - 1,	  // Set multiplex ratio (1 to 64) ... (height - 1)
	0xD3, 0x00,		  // Set display offset. 00 = no offset
	0x40 | 0x00,	  // Set start line address, at 0.
	0x8D, 0x14,		  // Charge Pump Setting, 14h = Enable Charge Pump
	0x20, 0x00,		  // Set Memory Addressing Mode - 00=Horizontal, 01=Vertical, 10=Page, 11=Invalid
	0xA0 | 0x00,	  // Set Segment Re-map
	0xC8 | 0x00,	  // Set COM Output Scan Direction
	0xDA, 0x12,		  // Set COM Pins Hardware Configuration - 128x32:0x02, 128x64:0x12
	0x81, 0x80,		  // Set contrast control register
	0xD9, 0x22,		  // Set pre-charge period (0x22 or 0xF1)
	0xDB, 0x20,		  // Set Vcomh Deselect Level - 0x00: 0.65 x VCC, 0x20: 0.77 x VCC (RESET), 0x30: 0.83 x VCC
	0xA4,			  // Entire Display ON (resume) - output RAM to display
	0xA6,			  // Set Normal/Inverse Display mode. A6=Normal; A7=Inverse
	0x2E,			  // Deactivate Scroll command
	0x21, 0x00, 0x7F, // Set column range
	0x22, 0x00, 0x07, // Set page range
	0xAF,			  // Set Display ON/OFF - AE=OFF, AF=ON
};
// clang-format on

static void I2C_WriteBytes(uint8_t dev_addr, uint8_t *data, uint16_t Size)
{
	uint32_t sizetmp = 0;
	uint32_t to;

	if(I2C_GetFlagStatus(I2C1, I2C_FLAG_BUSY) == SET) I2C_SoftwareResetCmd(I2C1);

	if(Size > MAX_NBYTE_SIZE)
	{
		I2C_TransferHandling(I2C1, dev_addr, MAX_NBYTE_SIZE, I2C_Reload_Mode, I2C_Generate_Start_Write);
		sizetmp = MAX_NBYTE_SIZE;
	}
	else
	{
		I2C_TransferHandling(I2C1, dev_addr, Size, I2C_AutoEnd_Mode, I2C_Generate_Start_Write);
		sizetmp = Size;
	}

	while(Size > 0)
	{
		to = I2C_TIMEOUT;
		while(I2C_GetFlagStatus(I2C1, I2C_ISR_TXIS) == RESET)
		{
			if(--to == 0) return;
		}

		I2C1->TXDR = (*data++);
		sizetmp--;
		Size--;

		if((sizetmp == 0) && (Size != 0))
		{
			to = I2C_TIMEOUT;
			while(I2C_GetFlagStatus(I2C1, I2C_ISR_TCR) == RESET)
			{
				if(--to == 0) return;
			}

			if(Size > MAX_NBYTE_SIZE)
			{
				I2C_TransferHandling(I2C1, dev_addr, MAX_NBYTE_SIZE, I2C_Reload_Mode, I2C_No_StartStop);
				sizetmp = MAX_NBYTE_SIZE;
			}
			else
			{
				I2C_TransferHandling(I2C1, dev_addr, Size, I2C_AutoEnd_Mode, I2C_No_StartStop);
				sizetmp = Size;
			}
		}
	}

	to = I2C_TIMEOUT;
	while(I2C_GetFlagStatus(I2C1, I2C_ISR_STOPF) == RESET)
	{
		if(--to == 0) return;
	}
	I2C_ClearFlag(I2C1, I2C_FLAG_STOPF);

	I2C1->CR2 &= (uint32_t)~((uint32_t)(I2C_CR2_SADD | I2C_CR2_HEAD10R | I2C_CR2_NBYTES | I2C_CR2_RELOAD | I2C_CR2_RD_WRN));
}

void ssd1315_init(void)
{
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOF, ENABLE);
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C1, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure = {0};
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_OD;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
	GPIO_Init(GPIOF, &GPIO_InitStructure);

	GPIO_PinAFConfig(GPIOF, GPIO_PinSource0, GPIO_AF_1);
	GPIO_PinAFConfig(GPIOF, GPIO_PinSource1, GPIO_AF_1);

	I2C_DeInit(I2C1);
	I2C_InitTypeDef I2C_InitStructure = {0};
	I2C_InitStructure.I2C_Mode = I2C_Mode_I2C;
	I2C_InitStructure.I2C_AnalogFilter = I2C_AnalogFilter_Enable;
	I2C_InitStructure.I2C_DigitalFilter = 0;
	I2C_InitStructure.I2C_Timing = 0x0010020A; // 400 kHz
	I2C_Init(I2C1, &I2C_InitStructure);
	I2C_Cmd(I2C1, ENABLE);

	I2C_TransferHandling(I2C1, 0, 1, I2C_AutoEnd_Mode, I2C_Generate_Start_Write);
	while(I2C_GetFlagStatus(I2C1, I2C_FLAG_TXE) == RESET)
		;
	I2C_SendData(I2C1, (uint8_t)GENERAL_CALL_RESET);
	I2C_ClearFlag(I2C1, I2C_FLAG_STOPF);
	I2C_SoftwareResetCmd(I2C1);

	delay_ms(100);

	I2C_WriteBytes(SSD1315_ADDR, init_seq, sizeof(init_seq));
	ssd1315_update();
}

void ssd1315_update(void)
{
	I2C_WriteBytes(SSD1315_ADDR, buffer, sizeof(buffer));
}

void ssd1315_fill(uint8_t pattern)
{
	memset(buffer + 1, pattern, sizeof(buffer) - 1);
}

void ssd1315_pixel(uint8_t x, uint8_t y, bool en)
{
	if(x >= 40 || y >= 72) return;
	x = 39 - x;
	en ? (buffer[1 + 28 + ((x >> 3) << 7) + y] |= (1 << (x & 0x7)))
	   : (buffer[1 + 28 + ((x >> 3) << 7) + y] &= ~(1 << (x & 0x7)));
}

void ssd1315_line_h(uint16_t x, uint16_t y, uint16_t length, uint8_t is_filled)
{
	for(uint16_t i = 0; i < length; i++)
	{
		ssd1315_pixel(x + i, y, is_filled);
	}
}

void ssd1315_line_v(uint16_t x, uint16_t y, uint16_t length, uint8_t is_filled)
{
	for(uint16_t i = 0; i < length; i++)
	{
		ssd1315_pixel(x, y + i, is_filled);
	}
}

void ssd1315_rect(int16_t x, int16_t y, int16_t w, int16_t h, bool fill, bool invert)
{
	if(w == 0 || h == 0) return;
	if(fill)
	{
		for(uint16_t _x = 0; _x < w; _x++)
			for(uint16_t _y = 0; _y < h; _y++)
				ssd1315_pixel(x + _x, y + _y, !invert);
	}
	else
	{
		ssd1315_line_h(x, y, w, !invert);
		ssd1315_line_h(x, y + h - 1, w, !invert);
		ssd1315_line_v(x, y, h, !invert);
		ssd1315_line_v(x + w - 1, y, h, !invert);
	}
}

void ssd1315_bargraph_v(uint16_t x,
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
		ssd1315_rect(x, py, w, strip, true, false);
		py += strip;
		ssd1315_rect(x, py, w, hole, true, true);
		py += hole;
	}
	if(py < y) ssd1315_rect(x, y, w, y - py, true, false);
}

void ssd1315_bargraph_h(uint16_t x,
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
		ssd1315_rect(px, y, strip, h, filled, false);
		px += strip;
		ssd1315_rect(px, y, hole, h, true, false);
		px += hole;
	}
	if(px < x) ssd1315_rect(px, y, x - px, h, true, false);
}

void ssd1315_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, bool en)
{
	int16_t dx = abs(x1 - x0);
	int16_t dy = -abs(y1 - y0);
	int16_t sx = x0 < x1 ? 1 : -1;
	int16_t sy = y0 < y1 ? 1 : -1;
	int16_t err = dx + dy;

	while(1)
	{
		ssd1315_pixel(x0, y0, en);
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

void ssd1315_char(int16_t x, int16_t y, const char c, const uint8_t *font, uint32_t font_sz, bool invert)
{
	uint32_t num_ch = 0;
	if(font[3] == 0 || font[3] == 1) num_ch = font_sz / font[0] / (font[1] / 8 + (font[1] % 8 ? 1 : 0));
	if(font[3] == 2 || font[3] == 3) num_ch = font_sz / font[1] / (font[0] / 8 + (font[0] % 8 ? 1 : 0));

	if(font[3] == 2)
	{
		// if(x + font[0] >= LCD_W || y + font[1] >= LCD_H) return;
		if(c < font[2]) return;
		uint32_t ch_offset = 4 + (c - font[2]) * font[1] * (font[0] / 8 + (font[0] % 8 ? 1 : 0));

		for(int16_t row = 0; row < font[1]; row++)
		{
			for(int16_t col = 0; col < font[0]; col++)
			{
				ssd1315_pixel(x + col, y + (font[1] - 1) - row,
							  !!(font[ch_offset] & (0x80 >> (col % 8))) ^ invert);
				if(col % 8 == 7) ch_offset++;
			}
			if(font[0] % 8) ch_offset++;
		}
	}
	else
	{
		// if(x + font[0] >= LCD_W || y + font[1] >= LCD_H) return;

		if(c >= font[2] + num_ch) return;
		if(c < font[2]) return;
		uint32_t ch_offset = 4 + (uint32_t)((c - font[2]) * ((uint32_t)((font[0]) < 8
																			? font[0] * ((font[1] + 7) / 8)
																			: (font[0] * font[1] + 7) / 8)));

		if(font[3] == 3)
		{
			for(int16_t j = 0; j < font[1]; j++)
			{
				for(int8_t k = 0; k < font[0] / 8; k++)
				{
					const char frame = font[ch_offset++];
					for(int8_t i = 0; i < 8; i++)
					{
						ssd1315_pixel(x + (8 - 1) - i + k * 8, y + (font[1] - 1) - j,
									  !!(frame & (1 << i)) ^ invert);
					}
				}
			}
		}
		else
		{
			for(int8_t row = font[1] - 1; row >= 0; row--)
			{
				for(int16_t col = 0; col < font[0]; col++)
				{
					ssd1315_pixel(x + col, y + row,
								  !!(font[ch_offset + col] & (1 << (font[3] == 1 ? 7 - row : row))) ^ invert);
				}
			}
		}
	}
}

void ssd1315_string(uint16_t x, uint16_t y, const uint8_t *font, uint32_t font_sz, bool invert, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(buf_print, sizeof(buf_print), format, args);
	va_end(args);
	for(char *it = buf_print; *it; it++)
	{
		ssd1315_char(x, y, *it, font, font_sz, invert);
		x += font[0] + 1;
	}
}

void ssd1315_dvd(void)
{
	static int32_t p[2] = {0, 0};
	static int32_t speed[2] = {1, 1};

#define DVD_FONT font5x8
	const int32_t size[2] = {5 * (DVD_FONT[0] + 1) - 1, 2 * DVD_FONT[1] + 1};

	ssd1315_fill(0);
	// ssd1315_rect(p[0], p[1], size[0], size[1]);
	ssd1315_string(p[0] + DVD_FONT[0] + 1, p[1] + DVD_FONT[1] + 1, F(font5x8), false, "DVD");
	ssd1315_string(p[0], p[1], F(font5x8), false, "VIDEO");
	p[0] += speed[0];
	p[1] += speed[1];
	if(p[0] == 0 && speed[0] < 0) speed[0] *= -1;
	if(p[1] == 0 && speed[1] < 0) speed[1] *= -1;
	if(p[0] + size[0] >= LCD_W - 1 && speed[0] > 0) speed[0] *= -1;
	if(p[1] + size[1] >= LCD_H - 1 && speed[1] > 0) speed[1] *= -1;
}