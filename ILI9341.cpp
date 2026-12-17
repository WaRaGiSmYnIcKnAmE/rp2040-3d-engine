#include "ILI9341.h"
#include "hardware/spi.h"
#include "hardware/dma.h"
#include "hardware/regs/spi.h"
#include "pico/stdlib.h"
#include "display/font.h"
#include <algorithm>
#include <initializer_list>

namespace {
auto* const port=spi0;
int dma=-1;
bool active=false;
void command(uint8_t cmd,const uint8_t* data=nullptr,size_t length=0) {
    gpio_put(ILI9341_CS_PIN,0);gpio_put(ILI9341_DC_PIN,0);
    spi_write_blocking(port,&cmd,1);
    if(length) {gpio_put(ILI9341_DC_PIN,1);spi_write_blocking(port,data,length);}
    gpio_put(ILI9341_CS_PIN,1);
}
void setWindow(int row,int rows) {
    const uint16_t lastX=SCREEN_WIDTH-1,lastY=uint16_t(row+rows-1);
    uint8_t x[]={0,0,uint8_t(lastX>>8),uint8_t(lastX)};
    uint8_t y[]={uint8_t(row>>8),uint8_t(row),uint8_t(lastY>>8),uint8_t(lastY)};
    command(0x2a,x,sizeof x);command(0x2b,y,sizeof y);
}
}
uint32_t ili9341_init() {
    for(unsigned pin:{ILI9341_CS_PIN,ILI9341_DC_PIN,ILI9341_RST_PIN}) {
        gpio_init(pin);gpio_put(pin,1);gpio_set_dir(pin,GPIO_OUT);
    }
    const uint32_t actual=spi_init(port,ILI9341_SPI_HZ);
    gpio_set_function(ILI9341_SCK_PIN,GPIO_FUNC_SPI);
    gpio_set_function(ILI9341_MOSI_PIN,GPIO_FUNC_SPI);
    gpio_put(ILI9341_RST_PIN,0);sleep_ms(10);gpio_put(ILI9341_RST_PIN,1);sleep_ms(120);
    command(0x01);sleep_ms(150);command(0x11);sleep_ms(120);
    const uint8_t rgb565=0x55,landscape=0x28; // MV + BGR: 320 columns, 240 rows
    command(0x3a,&rgb565,1);command(0x36,&landscape,1);
    command(0x29);sleep_ms(100);
    dma=dma_claim_unused_channel(true);
    dma_channel_config cfg=dma_channel_get_default_config(dma);
    channel_config_set_transfer_data_size(&cfg,DMA_SIZE_16);
    channel_config_set_read_increment(&cfg,true);
    channel_config_set_write_increment(&cfg,false);
    channel_config_set_dreq(&cfg,spi_get_dreq(port,true));
    dma_channel_configure(dma,&cfg,&spi_get_hw(port)->dr,nullptr,0,false);
    return actual;
}
void ili9341_wait() {
    if(!active) return;
    dma_channel_wait_for_finish_blocking(dma);
    // DMA completion only means last word reached the SPI FIFO. Keep CS low
    // until the shift register is idle. Discard RX and clear overrun.
    while(spi_is_busy(port)) tight_loop_contents();
    while(spi_is_readable(port)) (void)spi_get_hw(port)->dr;
    spi_get_hw(port)->icr=SPI_SSPICR_RORIC_BITS;
    gpio_put(ILI9341_CS_PIN,1);
    spi_set_format(port,8,SPI_CPOL_0,SPI_CPHA_0,SPI_MSB_FIRST);
    active=false;
}
void ili9341_send_band_async(const uint16_t* pixels,int firstRow,int rows) {
    if(dma<0 || !pixels || firstRow<0 || rows<=0 || firstRow>=SCREEN_HEIGHT || rows>SCREEN_HEIGHT-firstRow) return;
    ili9341_wait();
    setWindow(firstRow,rows);
    // Keep CS asserted across RAMWR and data.
    gpio_put(ILI9341_CS_PIN,0);gpio_put(ILI9341_DC_PIN,0);
    const uint8_t ramwr=0x2c;
    spi_write_blocking(port,&ramwr,1);
    gpio_put(ILI9341_DC_PIN,1);
    // 16-bit MSB-first SPI sends native RGB565 high byte first with no swap.
    spi_set_format(port,16,SPI_CPOL_0,SPI_CPHA_0,SPI_MSB_FIRST);
    dma_channel_set_read_addr(dma,pixels,false);
    dma_channel_set_trans_count(dma,uint32_t(SCREEN_WIDTH*rows),true);
    active=true;
}
void ili9341_fill_screen(uint16_t color) {
    alignas(4) static uint16_t row[SCREEN_WIDTH];
    std::fill_n(row,SCREEN_WIDTH,color);
    for(int y=0;y<SCREEN_HEIGHT;y++) ili9341_send_band_async(row,y,1);
    ili9341_wait();
}
void ili9341_draw_band_text(uint16_t* pixels,int firstRow,int rows,int x,int y,const char* text) {
    if(!pixels || !text || rows<=0) return;
    const int origin=x;
    for(;*text;++text) {
        if(*text=='\n'){x=origin;y+=7;continue;}
        if(y+5>firstRow && y<firstRow+rows) {
            const uint8_t* glyph=font_get_bitmap(*text);
            for(int col=0;col<5;col++) {
                const int px=x+col;if(px<0 || px>=SCREEN_WIDTH) continue;
                for(int r=0;r<5;r++) {
                    const int py=y+r-firstRow;
                    if(py>=0 && py<rows) pixels[py*SCREEN_WIDTH+px]=(glyph[r]&(1u<<(4-col)))?0xffff:0;
                }
            }
        }
        x+=6;
    }
}
