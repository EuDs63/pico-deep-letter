#include "scene.h"

V Scene::whale() const {
    // Leading edge of the rostrum. First seen beyond the shoal, the animal
    // turns across the light and dives beyond the viewer's right shoulder.
    float a=passage-12;
    return world(1.42f*a, 2.15f+2.5f*ease((a+2)/9)+.38f*sinf(.65f*a),
                 4.2f+std::min(23.f,.060f*(a-7)*(a-7)));
}

namespace {
V drift(const Scene& s,int i){
    float t=s.time;
    if(!i)return s.world(.18f*sinf(t*.51f),-.13f+.082f*sinf(2.32f*t),.72f+.11f*cosf(t*.61f));
    float phase=t*(i%2?.12f:-.09f)+i*2.4f;
    return s.world(sinf(phase)*(1.f+.37f*i),.12f*i-.42f+.53f*sinf(i+t*.49f)+.1f*sinf(t*2+i),
                   cosf(phase)*(1.f+.39f*i)+.75f);
}
void orient(Scene& s,V head,V forward){
    s.origin=head;
    V v=unit(V{forward.x,0,forward.z});
    if(v.len()>.9f)s.forward=v;
    s.right=cross(s.forward,up);
    for(int i=0;i<8;++i)s.jellies[i]={drift(s,i),{}};
    for(int i=0;i<84;++i)s.fish[i]={
        s.world((hash(3*i)-.5f)*4,-.65f+.28f*hash(3*i+1),.6f+2.6f*hash(3*i+2)),s.right*.35f};
    s.ready=true;
}

void school(Scene& s,float dt){
    float t=s.time;
    for(int i=0;i<84;++i){
        auto& f=s.fish[i];
        int group=i/28;
        float angle=(group==0?.36f:group==1?-.21f:.18f)*t+group*2.09f+.85f*hash(i+452);
        float r=1.26f+group*.77f+.7f*hash(i+111);
        V aim=s.world(r*sinf(angle),-.21f+.35f*group+.36f*sinf(angle*2.2f+t*.53f)+.48f*(hash(i+90)-.5f),
                       .43f+r*cosf(angle));
        float k=s.beckon*(group==0?1:group==1?.68f:.10f);
        V orbit=s.world(.30f*sinf(2.9f*t+i*3.87f),.12f*sinf(i*1.6f+3*t),.21f*cosf(i*3.87f+2.9f*t))-s.origin;
        aim=mix(aim,s.lure+orbit,k);
        aim.y=std::min(aim.y,s.water-.08f);
        V want=(aim-f.p)*2.65f;
        want=want*(std::min(1.f,(1.51f+k*.5f)/std::max(.001f,want.len())));
        for(int j=0;j<84;++j)if(i!=j){
            V d=f.p-s.fish[j].p;
            float l=dot(d,d);
            if(l<.0144f)want=want+d*((.0144f-l)*1800);
        }
        // Keep a wide berth around the eyes, even when a lure is close.
        V out=f.p-s.head;
        want=want+unit(out)*(4.f*sat((.50f-out.len())*5));
        if(s.deep<.9f){
            V near{}; float dist=.085f;
            for(V reef:s.reefs){
                V d=f.p+f.velocity*.12f-reef;
                float l=dot(d,d);
                if(l<dist){near=d;dist=l;}
            }
            if(dist<.085f){
                V n=unit(near);
                float push=sat((.29f-sqrtf(dist))*7)*(1-s.deep);
                want=want+(n*2.45f+cross(up,n)*.76f)*push;
            }
        }
        f.velocity=mix(f.velocity,want,1-expf(-dt*6.8f));
        f.p=f.p+f.velocity*dt;
    }
}
}
void step(Scene& s,float dt,V head,V forward){
    s.head=head;s.facing=forward;
    if(!(dt>0)){
        s.guide=s.keeper=-1;s.lost=s.hold=s.beckon=0;s.armed=false;
        s.pinched[0]=s.pinched[1]=false;
        return;
    }
    if(!s.ready)orient(s,head,forward);
    dt=std::min(.055f,dt);
    s.time+=dt;
    s.letter=std::max(0.f,s.letter-dt);
    s.cooldown=std::max(0.f,s.cooldown-dt);
    s.passage+=dt;
    int event=0;
    if(s.passage>36){
        s.passage=-42;
        ++s.passages;
    }
    int palm=-1,guide=-1;
    for(int i=0;i<2;i++){
        const auto& h=s.hands[i];
        float gap=(h.joints[5]-h.joints[10]).len();
        s.pinched[i]=h.active && gap<(s.pinched[i]?.042f:.027f);
        if(s.pinched[i])guide=i;
        if(h.active && !s.pinched[i] && h.palmUp.y>(s.keeper==i?.30f:.60f) &&
           gap>.041f && (h.joints[0]-head).len()>.23f && (palm<0 || i==s.keeper))palm=i;
    }
    if(!s.pinched[0]&&!s.pinched[1]&&(s.hands[0].active||s.hands[1].active))s.armed=true;
    if(s.pinched[0]&&s.pinched[1]){
        guide=-1;
        if(s.armed && (s.hands[0].joints[5]-s.hands[1].joints[5]).len()>.16f){
            s.hold+=dt;
            if(s.hold>.52f){
                s.armed=false;s.hold=0;
                if(s.passage<0)s.passage=0;
                else if(s.passage<31)s.passage=36-std::min(5.f,s.passage);
                event=3;
            }
        }
    } else s.hold=0;
    s.deep=ease(s.passage/5)*ease((36-s.passage)/5);
    s.inside=s.deep>=.9999f;
    s.water=s.origin.y-1.26f+3.1f*std::max(ease(s.time/14),s.deep);
    if(s.time<5 && s.deep<.6f)palm=-1;
    if(palm>=0){
        if(palm!=s.keeper){
            event=1;
            if(s.cooldown==0){++s.received;s.letter=4.8f;s.cooldown=7;}
        }
        s.keeper=palm;s.lost=0;
    }else if(s.keeper>=0){
        s.lost+=dt;
        if(guide==s.keeper || s.lost>.24f){
            s.keeper=-1;s.sent=1;s.release=s.jellies[0].p;event=2;
        }
    }
    s.sent=std::max(0.f,s.sent-dt*.46f);
    if(guide>=0){
        auto& h=s.hands[guide];
        V tip=(h.joints[5]+h.joints[10])*.5f;
        V p=tip+unit(tip-head)*.32f;
        s.lure=s.guide>=0?mix(s.lure,p,1-expf(-dt*12)):p;
        if(s.guide<0 && !event)event=4;
    }
    s.guide=guide;
    s.beckon+=(float(guide>=0)-s.beckon)*(1-expf(-dt*4));
    for(int i=0;i<8;++i){
        Jelly& j=s.jellies[i];
        bool captured=!i && s.keeper>=0;
        V dest=drift(s,i);
        if(captured)dest=s.hands[s.keeper].joints[0]+up*(.146f+.009f*sinf(3.7f*s.time));
        else if(!i)dest=dest+up*(.25f*sinf(s.sent*3.14f));
        dest.y=std::min(dest.y,s.water-.12f);
        float k=1-expf(-dt*(captured?7.f:3.2f));
        V before=j.p;
        j.p=mix(j.p,dest,k);
        j.velocity=mix(j.velocity,(j.p-before)*(1/dt),1-expf(-dt*7));
        j.catchTime+=(float(captured)-j.catchTime)*(1-expf(-dt*4));
    }
    school(s,dt);
    float voice=ease((s.passage-1)/6)*ease((31-s.passage)/12);
    V right=unit(cross(forward,up));
    mixSea(std::max(ease((s.time-3)/6),s.deep),dot(right,unit(s.whale()-head)),voice,s.jellies[0].catchTime,event);
}
