#include "fauna.h"

namespace {
void fish(Batch& b,V p,V x,V z,float len,float phase,bool amber){
    V y=unit(cross(z,x));
    V warm{1,.54f,.14f},cool{.35f,.83f,.94f};
    V ink=amber?warm:cool;
    float beat=sinf(phase);
    auto at=[&](float a,float h,float w){
        float bend=sat(-a*1.8f);
        return p+(x*a+y*h+z*(w+bend*bend*.19f*beat))*len;
    };
    V nose=at(.52f,0,0),tail=at(-.37f,0,0);
    V top=at(.13f,.136f,0),bottom=at(.12f,-.125f,0);
    for(float side:{-1.f,1.f}){
        V mid=at(.11f,.018f,.096f*side);
        b.face(nose,top,mid,ink*.71f);
        b.face(top,tail,mid,ink*.49f);
        b.face(nose,mid,bottom,ink);
        b.face(mid,tail,bottom,mix(ink,{.89f,1,1},.38f));
        b.face(mid,at(-.125f,-.09f,.17f*side),at(-.02f,-.03f,.052f*side),ink*.86f);
        V e=at(.307f,.029f,.053f*side);
        b.face(e+y*(len*.034f),e-(x+y)*(.024f*len),e+x*(.031f*len),{.002f,.015f,.04f},4);
        b.face(tail,at(-.66f,side*.192f,0),at(-.525f,0,0),ink);
    }
    b.face(top,at(-.16f,.21f,0),at(-.12f,.064f,0),ink*.77f);
}
void strand(Batch& b,V p,V end,float r,float phase,V color,float opacity,V eye,int pieces,bool frill){
    unsigned start=b.start();
    for(int j=0;j<=pieces;++j){
        float u=float(j)/pieces;
        float a=phase+u*7;
        float width=r*(frill?.052f+.055f*sinf(u*3.14f):.012f)*(1-.83f*u);
        V bend={sinf(a)*.26f+.11f*cosf(1.7f*a),.06f*sinf(a*2),cosf(a)*.27f};
        V pos=mix(p,end,u)+bend*(r*u);
        V x=unit(cross(eye-pos,up));
        for(float sign:{-1.f,1.f}){
            float offset=sign*width;
            if(frill)offset+=r*.06f*sinf(u*31.f+phase);
            b.data.push_back({pos+x*offset,up,color,3,u,0,opacity*(1-.78f*u)});
        }
    }
    b.grid(start,1,pieces);
}
}

void shoal(const Scene& s,Batch& b,Batch& lights){
    float t=s.time;
    for(int i=0;i<84;++i){
        const Fish& f=s.fish[i];
        if(f.p.y>s.water+.08f && s.deep<.9f)continue;
        V x=unit(f.velocity),z=unit(cross(x,up));
        bool gold=i%11==0;
        float len=.091f+.114f*hash(751+i);
        fish(b,f.p,x,z,len,12*t+i,gold);
        if(gold)lights.glow(f.p,.25f,{1,.42f,.07f},.14f);
    }
    if(s.guide>=0 || s.beckon>.045f)
        lights.glow(s.lure,.095f,{1,.78f,.42f},s.beckon,1);
    if(s.sent>0){
        for(int i=0;i<39;++i){
            float a=tau*hash(i+6);
            V dir={cosf(a),hash(i+44)*1.7f,sinf(a)};
            V p=s.release+dir*((1-s.sent)*(.17f+.42f*hash(i+15)));
            lights.glow(p,.021f,{1,.55f,.16f},s.sent,1);
        }
    }
    if(s.deep<.03f)return;
    // Distant shoals trace the path of the whale.
    for(int i=0;i<216;++i){
        float v=hash(i+39),a=t*.24f+v*2.7f+int(i/72)*2.07f;
        float r=5.8f+3.f*hash(73+i);
        V p=s.world(r*sinf(a),.5f+2.6f*sinf(.7f*a+i/72)+.85f*hash(i+3),r*cosf(a));
        V x=s.right*cosf(a)-s.forward*sinf(a);
        fish(b,p,x,cross(x,up),(.22f+.20f*hash(i+343))*s.deep,10*t+i,false);
    }
}

void lanterns(const Scene& s,Batch& b,Batch& lights){
    int order[8]={0,1,2,3,4,5,6,7};
    std::sort(order,order+8,[&](int i,int j){
        return (s.jellies[i].p-s.head).len()>(s.jellies[j].p-s.head).len();
    });
    for(int i:order){
        const Jelly& jelly=s.jellies[i];
        V p=jelly.p;
        float t=s.time, phase=t*2.32f+i*1.67f;
        float catchTime=jelly.catchTime;
        float pulse=.5f+.5f*sinf(phase);
        float r=(i?.084f+.114f*hash(80+i):.092f)*(1-.29f*catchTime);
        float width=r*(.87f+.16f*pulse);
        float h=r*(.95f-.26f*pulse);
        float alpha=ease((s.time-2-i*.24f)*.56f);
        if(!i && s.deep>.08f)alpha*=1-s.deep*.42f*(1-catchTime);
        if(p.y>s.water+.36f || alpha<.01f)continue;
        V blue={.068f,.78f,1}, violet={.61f,.39f,1}, amber={1,.48f,.117f};
        V core=i?(i%2?blue:violet):mix({1,.25f,.15f},{1,.79f,.25f},catchTime);
        V rim=i?mix(blue,violet,hash(i+215)):mix(amber,{1,.83f,.39f},.75f);
        lights.glow(p+up*(.32f*h),r*5.4f,core,(.22f+.08f*pulse)*alpha);
        lights.glow(p+up*(.14f*h),r*1.6f,rim,.58f*alpha,1);
        // Silk oral arms surrounded by finer, slowly curling tentacles.
        int count=i?16:32;
        for(int k=0;k<count;++k){
            float a=tau*k/count;
            bool frill=k%(count/4)==0;
            float len=(frill?1.77f:1.05f+2.23f*hash(k+328))*(1-.54f*catchTime);
            V dir={cosf(a),0,sinf(a)};
            V base=p+dir*(width*(frill?.23f:.87f));
            V end=p+dir*(width*(frill?.15f:.59f))-up*(len*r);
            end=end-jelly.velocity*(.12f*len*r*5)+V{sinf(t*1.6f+len),0,cosf(t+len)}*(r*len*.18f);
            strand(b,base,end,r,k+t*2.8f,mix(rim,core,.48f),alpha*(frill?.85f:.74f),s.head,frill?42:i?16:29,frill);
            if(k%3==0)lights.glow(end,r*.18f,rim,alpha*.7f,1);
        }
        unsigned start=b.start();
        int seg=i?48:90,rows=i?14:22;
        for(int j=0;j<=rows;j++){
            float u=float(j)/rows;
            float q=u*1.91f;
            for(int k=0;k<=seg;k++){
                float a=tau*k/seg;
                V dir{cosf(a),0,sinf(a)};
                float flutes=sinf(20*a+1.7f*u);
                float hem=.085f*sinf(a*10+phase)*u*u*u;
                V v=p+dir*(width*sinf(q)*(1+.037f*u*flutes))+up*(h*(cosf(q)+.26f+hem));
                V n=unit(dir*sinf(q)+up*cosf(q));
                b.data.push_back({v,n,mix(core,rim,u*u),2,a,u,alpha});
                if(j==rows && k%2==0)lights.glow(v,r*.125f,rim,.6f*alpha,1);
            }
        }
        b.grid(start,seg,rows);
    }
}

void marineSnow(const Scene& s,Batch& lights){
    for(int i=0;i<2450;++i){
        float speed=hash(i+900);
        float t=s.time;
        float u=hash(i+145)+t*(.007f+.014f*speed);
        float a=tau*hash(118+i);
        float r=.45f+5.7f*hash(227+i);
        bool bubble=i%16==0;
        float y=5.3f*(u-floorf(u)) -2.2f;
        V p=s.world(cosf(a)*r+.12f*sinf(2*t+13*a),y,r*sinf(a));
        float size=(bubble?.009f+.052f*speed:.006f+.023f*speed);
        float opacity=(bubble?.62f:.35f+.26f*sinf(t*2+791*speed))*ease((y+2.2f)*2)*ease(3.1f-y);
        lights.glow(p,size,{.65f,.94f,1},opacity,bubble?2:1);
    }
}
