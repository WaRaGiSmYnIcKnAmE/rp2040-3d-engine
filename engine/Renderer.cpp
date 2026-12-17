#include "Renderer.h"
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace {
constexpr int W=SCREEN_WIDTH, H=SCREEN_HEIGHT;
constexpr int Sub=16, Half=8; // screen coordinates Q4; sample at pixel centres
constexpr int XOne=65536; // scanline edge X Q16.16
constexpr int DOne=256;   // reciprocal depth gradient Q16.8
constexpr int MaxPoly=10; // a triangle clipped by six planes has at most nine vertices
struct ScreenVertex { int16_t x,y; uint16_t depth; };
struct CachedVertex { Vector3 view; ScreenVertex screen; uint8_t out; };
struct Edge { int32_t x,step; int16_t first,last; };
struct Triangle {
    Edge longEdge,top,bottom;
    int64_t depthBase,dx,dy; // depth Q8 evaluated at pixel centre (0,0)
    uint16_t color;
    bool longOnLeft;
};
static CachedVertex vertices[Renderer::MaxVertices];
static Triangle triangles[Renderer::MaxTriangles];
static constexpr unsigned BinWords=(Renderer::MaxTriangles+31)/32;
static uint32_t bins[Renderer::BandCount][BinWords];
static Renderer::Stats stats;
static int32_t zNear,zFar,focal; // focal in screen Q4
static bool backface;

int64_t planeDistance(const Vector3& p,int plane) {
    switch(plane) {
        case 0:return int64_t(p.z)-zNear;
        case 1:return int64_t(zFar)-p.z;
        case 2:return int64_t(p.z)*W*Half+int64_t(p.x)*focal;
        case 3:return int64_t(p.z)*W*Half-int64_t(p.x)*focal;
        case 4:return int64_t(p.z)*H*Half+int64_t(p.y)*focal;
        default:return int64_t(p.z)*H*Half-int64_t(p.y)*focal;
    }
}
uint8_t outcode(const Vector3& p) {
    uint8_t mask=0;
    for(int i=0;i<6;i++) if(planeDistance(p,i)<0) mask|=1u<<i;
    return mask;
}
Vector3 intersect(const Vector3& a,const Vector3& b,int64_t da,int64_t db,int plane) {
    // Canonical endpoint order makes shared-edge intersections independent
    // of triangle winding. t is Q18; only used on clipped triangles.
    if(da<0) return intersect(b,a,db,da,plane);
    const int64_t t=(da* (1LL<<18))/(da-db);
    auto lerp=[&](int32_t x,int32_t y){return fixedClamp(int64_t(x)+((int64_t(y)-x)*t>>18));};
    Vector3 p(lerp(a.x,b.x),lerp(a.y,b.y),lerp(a.z,b.z));
    if(plane==0) p.z=zNear;
    if(plane==1) p.z=zFar;
    return p;
}
ScreenVertex project(const Vector3& p) {
    // One division per transformed/projected vertex, not one per coordinate.
    // 46 reciprocal bits preserve subpixel precision at farPlane.
    const uint64_t inv=(1ULL<<46)/uint32_t(std::max(p.z,zNear));
    const int64_t r=int64_t(inv);
    const int32_t x=int32_t((int64_t(p.x)*r*focal)>>46);
    const int32_t y=int32_t((int64_t(p.y)*r*focal)>>46);
    const int32_t d=int32_t((uint64_t(zNear)*inv*65535u)>>46);
    return {int16_t(std::clamp<int32_t>(W*Half+x,0,W*Sub)),int16_t(std::clamp<int32_t>(H*Half-y,0,H*Sub)),uint16_t(std::clamp<int32_t>(d,1,65535))};
}
int32_t area(const ScreenVertex& a,const ScreenVertex& b,const ScreenVertex& c) {
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
int firstRow(int y) { return (y+Half-1)/Sub; } // ceil((y-8)/16), y >= 0
Edge edge(const ScreenVertex& a,const ScreenVertex& b) {
    Edge e{};
    e.first=firstRow(a.y); e.last=firstRow(b.y);
    if(a.y==b.y || e.first>=e.last) return e;
    e.step=int32_t(int64_t(b.x-a.x)*XOne/(b.y-a.y));
    e.x=int32_t(int64_t(a.x)*(XOne/Sub)+((int64_t(e.step)*(e.first*Sub+Half-a.y))/Sub));
    return e;
}
void submit(ScreenVertex a,ScreenVertex b,ScreenVertex c,uint16_t color,bool flip) {
    // +Z camera, screen Y downward: outward-facing triangles have positive area.
    const int32_t signedArea=area(a,b,c);
    if(!signedArea || (backface && ((signedArea<0)!=flip))) { ++stats.culled; return; }
    if(stats.triangles==Renderer::MaxTriangles) { ++stats.dropped; return; }
    // Compute affine reciprocal depth in screen space, independent of edge sort.
    const int64_t dxNum=int64_t(b.depth-a.depth)*(c.y-a.y)-int64_t(c.depth-a.depth)*(b.y-a.y);
    const int64_t dyNum=int64_t(c.depth-a.depth)*(b.x-a.x)-int64_t(b.depth-a.depth)*(c.x-a.x);
    Triangle t{};
    t.dx=(dxNum*Sub*DOne)/signedArea;
    t.dy=(dyNum*Sub*DOne)/signedArea;
    t.depthBase=int64_t(a.depth)*DOne+(t.dx*(Half-a.x)+t.dy*(Half-a.y))/Sub;
    if(a.y>b.y) std::swap(a,b);
    if(b.y>c.y) std::swap(b,c);
    if(a.y>b.y) std::swap(a,b);
    t.longEdge=edge(a,c); t.top=edge(a,b); t.bottom=edge(b,c);
    if(t.longEdge.first>=t.longEdge.last) { ++stats.culled; return; }
    t.longOnLeft=area(a,b,c)>0;
    t.color=color;
    unsigned idx=stats.triangles++;
    triangles[idx]=t;
    for(int band=t.longEdge.first/Renderer::BandHeight;band<=(t.longEdge.last-1)/Renderer::BandHeight;band++)
        bins[band][idx>>5]|=uint32_t(1)<<(idx&31);
}
void clipAndSubmit(const CachedVertex& a,const CachedVertex& b,const CachedVertex& c,uint16_t color,bool flip) {
    uint8_t mask=a.out|b.out|c.out;
    if(a.out&b.out&c.out) { ++stats.culled; return; }
    if(!mask) {submit(a.screen,b.screen,c.screen,color,flip);return;}
    ++stats.clipped;
    Vector3 poly[2][MaxPoly];
    poly[0][0]=a.view;poly[0][1]=b.view;poly[0][2]=c.view;
    int count=3,src=0;
    // Clip sequentially to all planes: numerical rounding of an intersection
    // could otherwise put it just outside a plane previously classified inside.
    for(int plane=0;plane<6 && count>=3;plane++) {
        int n=0;
        auto& in=poly[src];auto& out=poly[src^1];
        Vector3 prev=in[count-1];int64_t dp=planeDistance(prev,plane);
        for(int i=0;i<count;i++) {
            Vector3 cur=in[i];int64_t dc=planeDistance(cur,plane);
            if((dp<0)!=(dc<0)) {
                if(n==MaxPoly){++stats.invalid;return;}
                out[n++]=intersect(prev,cur,dp,dc,plane);
            }
            if(dc>=0) {
                if(n==MaxPoly){++stats.invalid;return;}
                out[n++]=cur;
            }
            prev=cur;dp=dc;
        }
        count=n;src^=1;
    }
    if(count<3){++stats.culled;return;}
    const auto p0=project(poly[src][0]);
    auto p1=project(poly[src][1]);
    for(int i=2;i<count;i++){
        auto p2=project(poly[src][i]);submit(p0,p1,p2,color,flip);p1=p2;
    }
}
inline int pixelX(int32_t x) {
    // ceil(x - 0.5), with signed floor shift, shared half-open edge rule.
    return (x+XOne/2-1)>>16;
}
inline uint16_t depthOf(int64_t d) {
    return uint16_t(std::clamp<int64_t>(d>>8,1,65535));
}
void rasterHalf(const Triangle& t,const Edge& shortEdge,int row0,int row1,uint16_t* color,uint16_t* depth) {
    int first=std::max<int>(row0,shortEdge.first),last=std::min<int>(row1,shortEdge.last);
    if(first>=last) return;
    const Edge& l=t.longOnLeft?t.longEdge:shortEdge;
    const Edge& r=t.longOnLeft?shortEdge:t.longEdge;
    int32_t lx=int32_t(int64_t(l.x)+int64_t(l.step)*(first-l.first));
    int32_t rx=int32_t(int64_t(r.x)+int64_t(r.step)*(first-r.first));
    int64_t rowDepth=t.depthBase+t.dy*first;
    for(int y=first;y<last;y++,lx+=l.step,rx+=r.step,rowDepth+=t.dy) {
        const int start=std::clamp(pixelX(lx),0,W),end=std::clamp(pixelX(rx),0,W);
        if(start>=end) continue;
        int offset=(y-row0)*W+start;
        int64_t value=rowDepth+t.dx*start;
        const int length=end-start;
        // Common path: 32-bit accumulator, native 16-bit depth/color stores.
        // Extreme subpixel slivers can exceed int32 gradient; fall back safely.
        const int64_t final=value+t.dx*length;
        if(t.dx>=INT32_MIN && t.dx<=INT32_MAX && value>=DOne && value<=65535*DOne+255 &&
           final>=DOne && final<=65535*DOne+255) {
            int32_t z=int32_t(value),step=int32_t(t.dx);
            uint16_t* d=depth+offset; uint16_t* p=color+offset;
            for(int i=0;i<length;i++,z+=step) {
                uint16_t q=uint16_t(z>>8);
                if(q>d[i]) { d[i]=q;p[i]=t.color; }
            }
        } else {
            for(int i=0;i<length;i++,value+=t.dx) {
                const uint16_t q=depthOf(value);
                if(q>depth[offset+i]){depth[offset+i]=q;color[offset+i]=t.color;}
            }
        }
    }
}
} // namespace

Renderer::Stats Renderer::prepare(const Camera& camera,const Scene& scene,bool cullBackfaces) {
    stats={};std::memset(bins,0,sizeof bins);backface=cullBackfaces;
    zNear=camera.nearPlane;zFar=camera.farPlane;
    if(zNear<FIXED_ONE/16 || zFar<=zNear || camera.fieldOfView<20*FIXED_ONE || camera.fieldOfView>150*FIXED_ONE) {
        ++stats.invalid;return stats;
    }
    // Calculate cot(FOV/2) using the existing degree lookup, once per frame.
    focal=int32_t(int64_t(H*Half)*fixedCos(camera.fieldOfView/2)/fixedSin(camera.fieldOfView/2));
    const Matrix4 view=camera.getViewMatrix();
    for(int i=0;i<scene.objectCount && i<MAX_OBJECTS;i++) {
        const Object* obj=scene.objects[i];
        if(!obj || !obj->visible || !obj->mesh) continue;
        const Mesh& mesh=*obj->mesh;
        if(mesh.vertices.size()>MaxVertices){++stats.invalid;continue;}
        const Matrix4 modelView=view*obj->getTransformationMatrix();
        uint8_t common=63;
        for(size_t j=0;j<mesh.vertices.size();j++) {
            auto& v=vertices[j];
            v.view=modelView*mesh.vertices[j].position;
            v.out=outcode(v.view);common&=v.out;
            if(!v.out) v.screen=project(v.view);
            ++stats.transformed;
        }
        if(common){stats.culled+=mesh.indices.size()/3;continue;}
        const uint16_t color=Color::color565(uint8_t(std::clamp(mesh.color.r,0,255)),uint8_t(std::clamp(mesh.color.g,0,255)),uint8_t(std::clamp(mesh.color.b,0,255)));
        const bool flip=(obj->scale.x<0)^(obj->scale.y<0)^(obj->scale.z<0);
        if(mesh.indices.size()%3) ++stats.invalid;
        for(size_t j=0;j+2<mesh.indices.size();j+=3) {
            const unsigned a=unsigned(mesh.indices[j]),b=unsigned(mesh.indices[j+1]),c=unsigned(mesh.indices[j+2]);
            ++stats.submitted;
            if(a>=mesh.vertices.size() || b>=mesh.vertices.size() || c>=mesh.vertices.size()){++stats.invalid;continue;}
            clipAndSubmit(vertices[a],vertices[b],vertices[c],j/3<mesh.triangleColors.size()?mesh.triangleColors[j/3]:color,flip);
        }
    }
    return stats;
}
int Renderer::bandRows(int band) {
    return band>=0 && band<BandCount ? std::min(BandHeight,H-band*BandHeight) : 0;
}
void Renderer::renderBand(int band,uint16_t* color,uint16_t* depth,uint16_t background) {
    const int rows=bandRows(band);
    if(!rows || !color || !depth) return;
    const int row0=band*BandHeight,row1=row0+rows;
    if(background==0) std::memset(color,0,rows*W*sizeof(uint16_t));else std::fill_n(color,rows*W,background);
    std::memset(depth,0,rows*W*sizeof(uint16_t));
    for(unsigned word=0;word<(stats.triangles+31)/32;word++) {
        uint32_t bits=bins[band][word];
        while(bits) {
            const unsigned idx=word*32+unsigned(__builtin_ctz(bits));
            bits&=bits-1;
            const auto& t=triangles[idx];
            rasterHalf(t,t.top,row0,row1,color,depth);
            rasterHalf(t,t.bottom,row0,row1,color,depth);
        }
    }
}
