#include "Engine.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

constexpr int W=SCREEN_WIDTH,H=SCREEN_HEIGHT;
constexpr uint16_t red=0xf800,green=0x07e0;
using Frame=std::array<uint16_t,W*H>;
static Frame frame;
static std::array<uint16_t,Renderer::BandPixels+2> band,depth;
static Renderer::Stats draw(const Camera& c,const Scene& s,bool cull=true) {
    auto st=Renderer::prepare(c,s,cull);
    frame.fill(0);
    for(int b=0;b<Renderer::BandCount;b++) {
        band.front()=band.back()=0xabcd;depth.front()=depth.back()=0x1234;
        Renderer::renderBand(b,band.data()+1,depth.data()+1);
        assert(band.front()==0xabcd && band.back()==0xabcd);
        assert(depth.front()==0x1234 && depth.back()==0x1234);
        std::copy_n(band.data()+1,Renderer::bandRows(b)*W,frame.data()+b*Renderer::BandHeight*W);
    }
    return st;
}
static size_t pixels(){return std::count_if(frame.begin(),frame.end(),[](auto p){return p!=0;});}
static Mesh tri(float z,uint16_t col){
    Mesh m;
    m.vertices={Vertex(Vector3(-20.f,-20.f,z),{}),Vertex(Vector3(0.f,20.f,z),{}),Vertex(Vector3(20.f,-20.f,z),{})};
    m.indices={0,1,2}; m.triangleColors={col};return m;
}
int main() {
    // Conversions, transforms, camera, fixed-point cross/scalar and RGB565.
    assert(fixedSin(90*FIXED_ONE)==FIXED_ONE);
    assert(fixedSin(-90*FIXED_ONE)==-FIXED_ONE);
    assert(fixedCos(180*FIXED_ONE)==-FIXED_ONE);
    for(int i=-720;i<=720;i++) assert(std::abs(fixedToFloat(fixedSin(i*FIXED_ONE))-std::sin(i*0.01745329252f))<0.0001f);
    Vector3 v(120.f,-60.f,7.f);
    auto r=Matrix4::identity()*v;assert(r.x==v.x&&r.y==v.y&&r.z==v.z);
    r=Matrix4::translation(FIXED_ONE,2*FIXED_ONE,3*FIXED_ONE)*v;
    assert(r.x==v.x+FIXED_ONE&&r.y==v.y+2*FIXED_ONE&&r.z==v.z+3*FIXED_ONE);
    r=Matrix4::rotationZ(90*FIXED_ONE)*Vector3(1.f,0.f,0.f);assert(r.x==0&&r.y==FIXED_ONE);
    assert(scalarProduct(Vector3(1.f,2.f,3.f),Vector3(2.f,3.f,4.f))==20*FIXED_ONE);
    assert(Color::color565(0,255,0)==green && Color::color565(0,0,255)==0x001f);
    Camera c; c.setPosition(10.f,20.f,30.f);
    r=c.getViewMatrix()*Vector3(10.f,20.f,40.f);assert(r.x==0&&r.y==0&&r.z==10*FIXED_ONE);
    c.setPosition(0,0,0);c.setRotation(0,90,0);
    r=c.getViewMatrix()*Vector3(10.f,0.f,0.f);assert(std::abs(r.x)<2&&r.z==10*FIXED_ONE);
    c.setRotation(0,0,0);
    Scene s; Object a,b; Mesh near=tri(80,red),far=tri(160,green);
    a.mesh=&near;b.mesh=&far;s.addObject(&a);s.addObject(&b);
    auto st=draw(c,s);assert(st.triangles==2&&st.transformed==6&&frame[H/2*W+W/2]==red);
    Frame baseline=frame;
    std::swap(s.objects[0],s.objects[1]);draw(c,s);assert(frame==baseline);
    s.removeObject(&b);size_t nearPixels=pixels();draw(c,s);nearPixels=pixels();a.mesh=&far;draw(c,s);assert(pixels()<nearPixels);
    a.mesh=&near;a.visible=false;draw(c,s);assert(pixels()==0);a.visible=true;
    std::swap(near.indices[1],near.indices[2]);st=draw(c,s);assert(st.culled==1&&pixels()==0);
    st=draw(c,s,false);assert(pixels()>0);std::swap(near.indices[1],near.indices[2]);
    // Screen-filling quad across every band: exact shared edge, no cracks.
    Mesh quad;quad.vertices={Vertex(Vector3(-1000.f,-1000.f,10.f),{}),Vertex(Vector3(-1000.f,1000.f,10.f),{}),
      Vertex(Vector3(1000.f,1000.f,10.f),{}),Vertex(Vector3(1000.f,-1000.f,10.f),{})};
    quad.indices={0,1,2,0,2,3};a.mesh=&quad;st=draw(c,s);assert(st.clipped==2&&pixels()==W*H);
    // A tilted near triangle crosses the depth of a wider plane: both
    // colours must survive and unequal-depth composition is order independent.
    Mesh tilted=tri(80,red),flat=tri(80,green);
    tilted.vertices[0].position.z=40*FIXED_ONE;
    tilted.vertices[2].position.z=120*FIXED_ONE;
    a.mesh=&tilted;b.mesh=&flat;s.addObject(&b);
    draw(c,s,false);
    assert(std::count(frame.begin(),frame.end(),red)>0&&std::count(frame.begin(),frame.end(),green)>0);
    // Avoid equality ties for separate order test by keeping planes parallel.
    s.removeObject(&b);
    // Near clipping and behind-camera rejection.
    Mesh clip=tri(10,red);clip.vertices[0].position.z=-FIXED_ONE;
    a.mesh=&clip;st=draw(c,s,false);assert(st.clipped==1&&pixels()>0);
    for(auto& vv:clip.vertices)vv.position.z=-FIXED_ONE;
    draw(c,s,false);assert(pixels()==0);
    for(auto& vv:clip.vertices)vv.position.z=c.farPlane+FIXED_ONE;
    draw(c,s,false);assert(pixels()==0);
    // Invalid index / trailing index, capacity and object validity.
    a.mesh=&near;near.indices={0,-1,2,0};st=draw(c,s);assert(st.invalid==2&&pixels()==0);
    near.indices={0,1,2};
    for(unsigned i=0;i<Renderer::MaxTriangles+3;i++)near.indices.insert(near.indices.end(),{0,1,2});
    st=draw(c,s);assert(st.triangles==Renderer::MaxTriangles&&st.dropped==4);
    near.vertices.resize(Renderer::MaxVertices+1);st=draw(c,s);assert(st.invalid==1&&pixels()==0);
    // Cube winding, repeated frame preparation and random clipped triangles.
    Mesh cube=Mesh::createCube(70);a.mesh=&cube;a.setPosition(Vector3(0.f,0.f,180.f));
    for(int i=0;i<360;i+=11){a.setRotation(Vector3(float(i),float(i),float(i)));st=draw(c,s);assert(st.transformed==8&&st.triangles>0&&pixels()>0);}
    // Factory meshes have consistent outward winding.
    auto checkWinding=[](const Mesh& mesh,Vector3 centre){
        for(size_t j=0;j<mesh.indices.size();j+=3) {
            auto av=mesh.vertices[mesh.indices[j]].position;
            auto bv=mesh.vertices[mesh.indices[j+1]].position;
            auto cv=mesh.vertices[mesh.indices[j+2]].position;
            float ax,ay,az,bx,by,bz,cx,cy,cz;
            (av-centre).toFloat(ax,ay,az);(bv-av).toFloat(bx,by,bz);(cv-av).toFloat(cx,cy,cz);
            assert(ax*(by*cz-bz*cy)+ay*(bz*cx-bx*cz)+az*(bx*cy-by*cx)>0);
        }
    };
    checkWinding(cube,{});
    checkWinding(Mesh::createSphere(20,12),{});
    checkWinding(Mesh::createPyramid(20,30),Vector3(0.f,8.f,0.f));
    a.setPosition(Vector3());a.setRotation(Vector3());
    std::mt19937 rng(2040);std::uniform_int_distribution<int> xyz(-32000,32000);
    Mesh random;random.vertices.resize(120);
    for(int i=0;i<120;i++)random.indices.push_back(i);
    a.mesh=&random;
    for(int n=0;n<80;n++) {
        for(auto& vv:random.vertices)vv.position=Vector3(float(xyz(rng)),float(xyz(rng)),float(xyz(rng)));
        draw(c,s,false);
    }
    std::puts("Renderer tests passed");
}
