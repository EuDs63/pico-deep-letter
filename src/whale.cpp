#include "fauna.h"

namespace {
struct Ring {float x,w,h,offset;};
// Half-width, half-height and centre of the body in metres. Dorsal and
// ventral lines taper independently towards the peduncle.
constexpr Ring profile[]={
    {0,.025f,.018f,.22f},{.12f,.59f,.29f,.19f},{.5f,1.05f,.62f,.12f},
    {1.2f,1.42f,.92f,.045f},{2.6f,1.62f,1.34f,-.10f},{4.3f,1.7f,1.62f,-.05f},
    {5.7f,1.69f,1.63f,.06f},{7.4f,1.48f,1.49f,.14f},{9.3f,1.04f,1.16f,.22f},
    {10.7f,.72f,.87f,.21f},{12,.43f,.63f,.06f},{13.5f,.285f,.405f,-.03f},
    {14.25f,.23f,.29f,0},{14.82f,.135f,.14f,0},{15.08f,.01f,.01f,0}};
Ring section(float x){
    for(int i=1;i<15;i++)if(x<=profile[i].x){
        Ring a=profile[i-1],b=profile[i];
        float u=sat((x-a.x)/(b.x-a.x));
        return {x,a.w+(b.w-a.w)*u,a.h+(b.h-a.h)*u,a.offset+(b.offset-a.offset)*u};
    }
    return profile[14];
}
struct Whale {
    V head,back,near;
    float t,tilt;
    V spine(float x)const{
        float a=x/15;
        float y=sinf(t*1.37f-x*.32f)*a*a*1.68f+.09f*x;
        return head+back*x+up*y+near*(tilt*x+.49f*a*sinf(.48f*x-t*.66f));
    }
    V skin(float x,float a)const{
        Ring r=section(x);
        return spine(x)+near*(r.w*cosf(a))+up*(r.offset+r.h*sinf(a));
    }
    V normal(float x,float a)const{
        return unit(cross(skin(x+.03f,a)-skin(x-.03f,a),skin(x,a+.009f)-skin(x,a-.009f)))*-1;
    }
};
void bead(Batch& b,V p,V x,V y,V z,V ink,float mat=1){
    unsigned start=b.start();
    for(int j=0;j<=7;++j){
        float v=tau*(j/14.f-.25f);
        for(int k=0;k<=12;k++){
            float a=k*tau/12;
            V d=(x*cosf(a)+z*sinf(a))*cosf(v)+y*sinf(v);
            b.data.push_back({p+d,unit(d),ink,mat,0,0,1});
        }
    }
    b.grid(start,12,7);
}
}
void leviathan(const Scene& s,Batch& b,Batch& light){
    if(s.passage<1 || s.passage>35)return;
    float t=s.time;
    Whale w{s.whale(),s.right*-1,s.forward*-1,t,.135f*sinf(.29f*(s.passage-8))};
    V slate{.041f,.097f,.156f},ivory{.58f,.77f,.79f};
    unsigned start=b.start();
    for(int j=0;j<=96;++j){
        float x=15.075f*(.5f-.5f*cosf(tau*j/192));
        Ring r=section(x),dr=section(x+.03f),dl=section(x-.03f);
        V spine=w.spine(x);
        V tangent=w.spine(x+.03f)-w.spine(x-.03f)+up*(dr.offset-dl.offset);
        for(int k=0;k<=72;++k){
            float a=tau*k/72;
            float border=.23f+.31f*ease((x-3)/1.7f)+.055f*sinf(4*x)+.036f*sinf(7.6f*x);
            float pale=ease((-sinf(a)-border)*7.4f)*(.96f-.73f*ease((x-7)/4));
            V color=mix(slate,ivory,pale);
            V point=spine+w.near*(r.w*cosf(a))+up*(r.offset+r.h*sinf(a));
            V dx=tangent+w.near*((dr.w-dl.w)*cosf(a))+up*((dr.h-dl.h)*sinf(a));
            V da=up*(r.h*cosf(a))-w.near*(r.w*sinf(a));
            b.data.push_back({point,unit(cross(da,dx)),color,0,x,a,1});
        }
    }
    b.grid(start,72,96);
    // Long scalloped pectoral flippers sweep into the current. Both wings
    // have a rounded leading edge and a thin trailing edge.
    for(float sign:{-1.f,1.f}){
        V side=w.near*sign;
        start=b.start();
        for(int j=0;j<=36;j++){
            float v=j/36.f;
            float spread=3.95f*v;
            float beat=.48f+.42f*sinf(.81f*t+v*1.86f);
            float width=.051f+.67f*powf(std::max(.001f,sinf((v*.78f+.22f)*3.14159f)),.82f);
            width*=1+.054f*cosf(v*51.f);
            V p=w.spine(4.5f)+w.back*(1.f*v+1.94f*v*v)+side*(1.34f+spread*(1-.20f*beat))-up*(.34f+(.34f+beat*.49f)*spread);
            for(int k=0;k<=12;++k){
                float a=k*tau/12;
                V x=unit(w.back-side*(.31f+v*.72f)+up*.23f);
                V y=unit(up+side*.43f-w.back*.08f);
                V n=unit(x*(cosf(a)*.28f)+y*sinf(a));
                V ink=mix(slate,ivory,.4f+.45f*v-.21f*sinf(a));
                b.data.push_back({p+(x*cosf(a)+y*(.235f*sinf(a)))*width,n,ink,0,9+v*4,a,1});
            }
        }
        b.grid(start,12,36);
        // Flukes flex with a phase lag across their span.
        start=b.start();
        V tangent=unit(w.spine(14.9f)-w.spine(14.55f));
        V rise=unit(cross(w.near,tangent))*-1;
        for(int j=0;j<=32;++j){
            float v=j/32.f;
            float width=.055f+(.62f+.53f*sinf(v*3.14f))*sqrtf(1-v);
            V p=w.spine(14.55f)+side*(3.17f*v)+tangent*(.59f*v+1.47f*v*v)+up*(.48f*v*v*sinf(1.37f*t-5.3f));
            for(int k=0;k<=12;++k){
                float a=k*tau/12;
                V n=unit(tangent*(cosf(a)*.2f)+rise*sinf(a));
                V ink=mix(slate,ivory, .13f+.39f*sat(-sinf(a))+.22f*v);
                b.data.push_back({p+tangent*(width*cosf(a))+rise*(.21f*width*sinf(a)),n,ink,0,10+v*5,a,1});
            }
        }
        b.grid(start,12,32);
        // Mouth seam from the rostrum to just behind the eye.
        start=b.start();
        for(int j=0;j<=48;++j){
            float u=j/48.f,x=.018f+3.36f*u;
            float a=.045f-.23f*sinf(u*2.25f)-.064f*u;
            if(sign<0)a=tau*.5f-a;
            for(float off:{-.018f,.018f}){
                V n=w.normal(x,a+off);
                b.data.push_back({w.skin(x,a+off)+n*.018f,n,{.011f,.021f,.041f},0,x,a,1});
            }
        }
        b.grid(start,1,48);
        V eye=w.skin(3.62f,sign>0?-.142f:tau*.5f+.142f);
        bead(b,eye,w.back*.24f,up*.138f,side*.068f,{.006f,.016f,.034f});
        V iris=eye+side*.063f;
        bead(b,iris,w.back*.094f,up*.088f,side*.023f,{1,.64f,.21f},4);
        bead(b,iris+side*.024f,w.back*.054f,up*.048f,side*.012f,{.015f,.021f,.024f},4);
        light.glow(iris+side*.043f+up*.026f-w.back*.04f,.076f,{1,1,.88f},.88f,1);
        light.glow(iris+side*.064f,.75f,{1,.41f,.09f},.26f);
        for(int i=0;i<28;++i){
            float x=.18f+hash(4*i+91)*2.62f,a=.1f+hash(i+12)*1.05f;
            if(sign<0)a=tau*.5f-a;
            float r=.027f+.038f*hash(i+18);
            bead(b,w.skin(x,a),w.back*r,up*r,side*r,{.13f,.27f,.32f});
        }
        V root=w.spine(9.77f)+up*1.12f;
        V tip=root+w.back*.67f+up*.72f;
        b.face(root-w.back*.96f,tip,root+side*.21f,slate,0);
        b.face(root+side*.21f,tip,root+w.back*.90f,slate,0);
    }
}
