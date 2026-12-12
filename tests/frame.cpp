#include "scene.h"
void drawRoom(const float*){}
void mixSea(float,float,float,float,int){}
extern "C" __declspec(dllexport) void frame(float elapsed,float angle,float aspect,int mode,int yaw){
    Scene s;
    s.mr=mode==1;
    V eye{};
    for(int i=0;i<int(elapsed*90);++i){
        if(mode==2 && i>(elapsed-2.f)*90){
            Hand& h=s.hands[0];h.active=true;
            h.palmUp=up;
            h.joints[0]={0,-.193f,-.44f};
            h.joints[1]={.012f,-.23f,-.38f};
            for(int j=2;j<=5;++j)h.joints[j]=h.joints[0]+V{.016f*j,0,.015f*(2-j)};
            for(int k=0;k<4;++k)for(int j=0;j<5;++j)
                h.joints[6+k*5+j]=h.joints[0]+V{(.018f+.002f*j)*(1.45f-k),.002f*j*j,-.027f*j};
        }
        step(s,1/90.f,eye,{0,0,-1});
    }
    float pitch=angle*tau/360,turn=yaw*tau/360;
    float f=mode==2?2.48f:1.53f;
    V z={-sinf(turn)*cosf(pitch),-sinf(pitch),cosf(turn)*cosf(pitch)};
    V x=unit(cross(up,z)),y=cross(z,x);
    float n=.032f,farClip=100;
    float b=(n+farClip)/(n-farClip),d=2*n*farClip/(n-farClip);
    x=x*(f/aspect);y=y*f;
    float vp[]={x.x,y.x,b*z.x,-z.x,x.y,y.y,b*z.y,-z.y,x.z,y.z,b*z.z,-z.z,
        -dot(x,eye),-dot(y,eye),d-b*dot(z,eye),dot(z,eye)};
    initGraphics(nullptr);
    prepare(s);
    render(s,vp,eye);
    shutdownHands();shutdownGraphics();
}
