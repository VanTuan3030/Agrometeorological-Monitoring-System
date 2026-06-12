#include "ssd1306.h"
#include <string.h>
#include <stdlib.h>

static uint8_t SSD1306_Buffer[SSD1306_BUFFER_SIZE];
static SSD1306_t SSD1306;

void ssd1306_WriteCommand(uint8_t byte) {
    HAL_I2C_Mem_Write(&SSD1306_I2C_PORT, SSD1306_I2C_ADDR, 0x00, 1, &byte, 1, HAL_MAX_DELAY);
}

void ssd1306_WriteData(uint8_t* buffer, size_t buff_size) {
    HAL_I2C_Mem_Write(&SSD1306_I2C_PORT, SSD1306_I2C_ADDR, 0x40, 1, buffer, buff_size, HAL_MAX_DELAY);
}

void ssd1306_Init(void) {
    HAL_Delay(100); // Chờ màn hình ổn định
    ssd1306_SetDisplayOn(0);

    // Khởi tạo theo lệnh SH1106
    ssd1306_WriteCommand(0xAE); // Display OFF
    ssd1306_WriteCommand(0xA8); // Multiplex ratio
    ssd1306_WriteCommand(0x3F);
    ssd1306_WriteCommand(0xD3); // Display offset
    ssd1306_WriteCommand(0x00);
    ssd1306_WriteCommand(0x40); // Start line
    ssd1306_WriteCommand(0xA1); // Segment remap
    ssd1306_WriteCommand(0xC8); // COM scan direction
    ssd1306_WriteCommand(0xDA); // COM pins
    ssd1306_WriteCommand(0x12);
    ssd1306_WriteCommand(0x81); // Contrast
    ssd1306_WriteCommand(0xFF);
    ssd1306_WriteCommand(0xA4); // Output RAM
    ssd1306_WriteCommand(0xA6); // Normal display
    ssd1306_WriteCommand(0xD5); // Clock div
    ssd1306_WriteCommand(0x80);
    ssd1306_WriteCommand(0x8D); // Charge pump
    ssd1306_WriteCommand(0x14);

    ssd1306_SetDisplayOn(1);
    ssd1306_Fill(Black);
    ssd1306_UpdateScreen();
}

void ssd1306_Fill(SSD1306_COLOR color) {
    memset(SSD1306_Buffer, (color == Black) ? 0x00 : 0xFF, SSD1306_BUFFER_SIZE);
}

void ssd1306_UpdateScreen(void) {
    for(uint8_t i = 0; i < 8; i++) {
        ssd1306_WriteCommand(0xB0 + i);
        // SH1106 Offset 2 pixels
        ssd1306_WriteCommand(0x02);
        ssd1306_WriteCommand(0x10);
        HAL_I2C_Mem_Write(&SSD1306_I2C_PORT, SSD1306_I2C_ADDR, 0x40, 1, &SSD1306_Buffer[SSD1306_WIDTH * i], SSD1306_WIDTH, 100);
    }
}

void ssd1306_DrawPixel(uint8_t x, uint8_t y, SSD1306_COLOR color) {
    if(x >= SSD1306_WIDTH || y >= SSD1306_HEIGHT) return;
    if(color == White) SSD1306_Buffer[x + (y / 8) * SSD1306_WIDTH] |= 1 << (y % 8);
    else SSD1306_Buffer[x + (y / 8) * SSD1306_WIDTH] &= ~(1 << (y % 8));
}

char ssd1306_WriteChar(char ch, SSD1306_Font_t Font, SSD1306_COLOR color) {
    uint32_t i, b, j;
    if (ch < 32 || ch > 126) return 0;
    for(i = 0; i < Font.height; i++) {
        b = Font.data[(ch - 32) * Font.height + i];
        for(j = 0; j < Font.width; j++) {
            if((b << j) & 0x8000) ssd1306_DrawPixel(SSD1306.CurrentX + j, (SSD1306.CurrentY + i), color);
            else ssd1306_DrawPixel(SSD1306.CurrentX + j, (SSD1306.CurrentY + i), !color);
        }
    }
    SSD1306.CurrentX += Font.width;
    return ch;
}

char ssd1306_WriteString(char* str, SSD1306_Font_t Font, SSD1306_COLOR color) {
    while (*str) {
        ssd1306_WriteChar(*str++, Font, color);
    }
    return 0;
}

void ssd1306_SetCursor(uint8_t x, uint8_t y) {
    SSD1306.CurrentX = x;
    SSD1306.CurrentY = y;
}

void ssd1306_SetDisplayOn(const uint8_t on) {
    ssd1306_WriteCommand(on ? 0xAF : 0xAE);
}
