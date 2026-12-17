#pragma once
#include <cstdint>
#include <cstddef>
#include "Defines.h"

// Original repository wiring. Change explicitly here for your board.
inline constexpr unsigned ILI9341_RST_PIN=14, ILI9341_DC_PIN=15, ILI9341_CS_PIN=13;
inline constexpr unsigned ILI9341_SCK_PIN=6, ILI9341_MOSI_PIN=7;
// Configurable conservative starting point in CMake. Test higher SPI rates
// on actual hardware; requested rate may be rounded down by the SPI divider.
#ifndef ILI9341_SPI_HZ
#define ILI9341_SPI_HZ 32000000
#endif
uint32_t ili9341_init();
// Begin DMA of a full-width band. Buffer stays owned by DMA until wait().
void ili9341_send_band_async(const uint16_t* pixels,int firstRow,int rows);
void ili9341_wait();
void ili9341_fill_screen(uint16_t color);
void ili9341_draw_band_text(uint16_t* pixels,int firstRow,int rows,int x,int y,const char* text);
