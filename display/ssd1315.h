#ifndef SSD1315_H__
#define SSD1315_H__

#include <stdbool.h>
#include <stdint.h>

#define LCD_W 40
#define LCD_H 72

void ssd1315_init(void);
void ssd1315_update(void);

void ssd1315_fill(uint8_t pattern);
void ssd1315_pixel(uint8_t x, uint8_t y, bool en);

void ssd1315_line_h(uint16_t x, uint16_t y, uint16_t length, uint8_t is_filled);
void ssd1315_line_v(uint16_t x, uint16_t y, uint16_t length, uint8_t is_filled);
void ssd1315_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, bool en);
void ssd1315_rect(int16_t x, int16_t y, int16_t w, int16_t h, bool fill, bool invert);

void ssd1315_bargraph_v(uint16_t x, uint16_t y, uint16_t w, uint16_t h, int val, uint16_t strip, uint16_t hole);
void ssd1315_bargraph_h(uint16_t x, uint16_t y, uint16_t w, uint16_t h, float val, uint16_t strip, uint16_t hole, bool filled);

void ssd1315_char(int16_t x, int16_t y, const char c, const uint8_t *font, uint32_t font_sz, bool invert);
void ssd1315_string(uint16_t x, uint16_t y, const uint8_t *font, uint32_t font_sz, bool invert, const char *format, ...) __attribute__((format(printf, 6, 7)));
void ssd1315_dvd(void);

#endif // SSD1315_H__