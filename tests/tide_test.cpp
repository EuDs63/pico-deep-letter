#include "scene.h"
#include <cassert>
#include <cstdio>
#define SEA_TEST
#include "../src/audio.cpp"

static constexpr V fwd{0,0,-1};
void test(int hz){
    Scene s;
    s.mr=true;
    float dt=1.f/hz;
    auto run=[&](float secs){
        for(int i=0;i<lround(secs*hz);i++){
            step(s,dt,{},fwd);
            assert(s.deep>=0 && s.deep<=1);
            for(const Fish& f:s.fish)assert(f.p.len()<8 && f.velocity.len()<7);
            for(const auto& j:s.jellies)assert(j.p.len()<7);
        }
    };
    run(16);
    assert(s.water>1.8f && !s.inside);
    auto& left=s.hands[0];
    left.active=true;left.palmUp=up;
    left.joints[0]={-.1f,-.17f,-.38f};
    left.joints[5]={-.13f,-.15f,-.43f};
    left.joints[10]={-.19f,-.15f,-.48f};
    run(1);
    assert(s.received==1 && s.letter>3 && s.keeper==0 && s.jellies[0].catchTime>.97f);
    assert((s.jellies[0].p-left.joints[0]-up*.146f).len()<.014f);
    left.active=false;
    run(.1f);assert(s.keeper==0);
    run(.3f);assert(s.keeper==-1 && s.sent>0);
    left.active=true;left.joints[10]=left.joints[5];
    run(2);assert(s.guide==0 && s.beckon>.99f);
    int near=0;
    for(int i=0;i<28;i++)near+=(s.fish[i].p-s.lure).len()<.5f;
    assert(near>20);
    left.joints[10].x+=.035f;
    run(.1f);assert(s.guide==0);
    auto& right=s.hands[1];
    right.active=true;
    right.joints[5]=right.joints[10]={.17f,-.20f,-.42f};
    run(.35f);assert(s.passage<0);
    run(6.f);assert(s.inside && !s.armed);
    run(1.f);assert(s.inside);
    float t=s.time;
    step(s,0,{},fwd);
    assert(!s.armed && s.time==t && s.guide==-1);
    run(1);assert(s.inside);
    left.joints[10].x+=.03f;right.joints[10].x+=.06f;
    run(.2f);assert(s.armed);
    left.joints[10]=left.joints[5];right.joints[10]=right.joints[5];
    run(6);assert(!s.inside && s.deep==0 && s.passages==1);
    printf("PASS %d Hz track, lose, pinch, shoal(%d), summon, pause, return\n",hz,near);
}
void soundTest(){
    float out[512];
    double energy=0,side=0;
    float peak=0;
    for(int i=0;i<1800;++i){
        mixSea(1,i>900?-1:1,1,.5f,i%250==0?1+(i/250)%4:0);
        mixer.render(out,256);
        for(int k=0;k<512;k+=2){
            float l=out[k],r=out[k+1];
            assert(std::isfinite(l+r));
            peak=std::max({fabsf(l),fabsf(r),peak});
            energy+=l*l+r*r;
            if(i>980)side+=l*l-r*r;
        }
    }
    assert(peak<.45f && energy>200 && side>80);
    printf("PASS stereo audio, peak %.3f, RMS %.3f, directional energy %.1f\n",peak,sqrt(energy/(1800*512)),side);
}
int main(){
    for(int i:{60,72,90,120})test(i);
    Scene s;
    s.mr=true;
    for(int i=1;i<=90*75;++i){
        step(s,1.f/90,{},fwd);
        if(i==90*43)assert(s.inside && s.whale().y>2.f);
    }
    assert(s.passages==1 && !s.inside);
    Scene a=s,b=s;
    V p=s.fish[0].p+s.fish[0].velocity*.12f;
    b.reefs.push_back(p+V{.06f,0,0});
    step(a,.02f,{},fwd);
    step(b,.02f,{},fwd);
    assert(b.fish[0].velocity.x<a.fish[0].velocity.x-.13f);
    puts("PASS automatic journey and depth avoidance");
    soundTest();
}
