#include "pico/stdlib.h"
#include "pico/time.h"
#include "Engine.h"
#include "ILI9341.h"
#include <cstdio>

namespace {
alignas(4) uint16_t bands[2][Renderer::BandPixels];
alignas(4) uint16_t depth[Renderer::BandPixels];
}
int main() {
    stdio_init_all();
    const uint32_t spiHz=ili9341_init();
    Camera camera;
    Mesh cube=Mesh::createCube(70);
    cube.triangleColors={0xf800,0xf800,0x07e0,0x07e0,0x001f,0x001f,
                         0xffe0,0xffe0,0xf81f,0xf81f,0x07ff,0x07ff};
    Mesh pyramid=Mesh::createPyramid(60,70);
    pyramid.triangleColors={0xfd20,0xffe0,0x867f,0x07e0,0x7800,0x7800};
    Object a,b;
    a.mesh=&cube;b.mesh=&pyramid;
    a.setPosition(Vector3(-48.0f,0.0f,180.0f));
    b.setPosition(Vector3(45.0f,-25.0f,205.0f));
    Scene scene;
    scene.addObject(&a);scene.addObject(&b);
    uint64_t epoch=time_us_64(),last=epoch;
    unsigned frames=0, fps=0,setupUs=0,renderUs=0,frameUs=0;
    char hud[128];
    while(true) {
        const uint64_t start=time_us_64();
        // Time-based animation; no floating point or unbounded angle counter.
        int32_t angle=int32_t(((start-epoch)/10000)%360)*FIXED_ONE;
        a.setRotation(Vector3(angle,angle,angle/2));b.setRotation(Vector3(0,angle,0));
        auto stats=Renderer::prepare(camera,scene);
        const unsigned setup=unsigned(time_us_64()-start);
        std::snprintf(hud,sizeof hud,"FPS %u  TRI %u  DROP %u\nSET %u  DRAW %u us\nFRAME %u us  SPI %u kHz",
                      fps,stats.triangles,stats.dropped+stats.invalid,setupUs,renderUs,frameUs,unsigned(spiHz/1000));
        unsigned draw=0;
        for(int band=0;band<Renderer::BandCount;band++) {
            // Previous band's DMA reads the other buffer. CPU is free to draw.
            uint16_t* pixels=bands[band&1];
            const uint64_t drawStart=time_us_64();
            Renderer::renderBand(band,pixels,depth);
            const int y=band*Renderer::BandHeight,rows=Renderer::bandRows(band);
            ili9341_draw_band_text(pixels,y,rows,4,4,hud);
            draw+=unsigned(time_us_64()-drawStart);
            ili9341_send_band_async(pixels,y,rows);
        }
        ili9341_wait();
        setupUs=setup;renderUs=draw;frameUs=unsigned(time_us_64()-start);
        ++frames;
        const uint64_t now=time_us_64();
        if(now-last>=1000000) {fps=unsigned((uint64_t(frames)*1000000)/(now-last));frames=0;last=now;}
    }
}
