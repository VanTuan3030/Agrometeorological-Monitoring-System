#ifndef __SSD1306_CONF_H__
#define __SSD1306_CONF_H__

// Chọn chip F1 cho Blue Pill
#define STM32F1

// Sử dụng I2C
#define SSD1306_USE_I2C

// Cấu hình cổng I2C và địa chỉ (SH1106 thường là 0x3C)
#define SSD1306_I2C_PORT        hi2c1
#define SSD1306_I2C_ADDR        (0x3C << 1)

// Kích thước màn hình 1.3 inch
#define SSD1306_WIDTH           128
#define SSD1306_HEIGHT          64

// Các Font chữ sử dụng
#define SSD1306_INCLUDE_FONT_6x8
#define SSD1306_INCLUDE_FONT_7x10
#define SSD1306_INCLUDE_FONT_11x18
#define SSD1306_INCLUDE_FONT_16x26

#endif /* __SSD1306_CONF_H__ */
