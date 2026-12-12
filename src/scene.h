#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
struct V {
 float x=0,y=0,z=0;
 V operator+(V v)const{return {x+v.x,y+v.y,z+v.z};}
 V operator-(V v)const{return {x-v.x,y-v.y,z-v.z};}
 V operator*(float s)const{return {x*s,y*s,z*s};}
 float len()const{return sqrtf(x*x+y*y+z*z);}
};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V unit(V v){return v*(1.f/std::max(.000001f,v.len()));}
inline float sat(float t){return std::clamp(t,0.f,1.f);}
inline float ease(float t){t=sat(t);return t*t*(3-2*t);}
inline V mix(V a,V b,float t){return a+(b-a)*t;}
inline float hash(unsigned n){n*=0x9e3779b1u;n^=n>>16;n*=0x85ebca6bu;n^=n>>13;return (n>>8)/16777216.f;}
constexpr V up{0,1,0};
constexpr float tau=6.28318530718f;
struct Hand {
    bool active=false;
    V joints[26]{};
    float radii[26]{};
    V palmUp{};
};
struct Fish {V p,velocity;};
struct Jelly {V p,velocity; float catchTime=0;};
struct Scene {
    bool mr=false,ready=false,inside=false,armed=true;
    bool pinched[2]{};
    Hand hands[2];
    V head{},facing{}, origin{},right{1,0,0},forward{0,0,-1};
    float time=0, water=-1.25f, deep=0, passage=-30, hold=0, lost=0, beckon=0, sent=0;
    float letter=0,cooldown=0;
    int received=0;
    int keeper=-1, guide=-1, passages=0;
    V lure{},release{};
    std::vector<V> reefs;
    Fish fish[84]{};
    Jelly jellies[8]{};
    V world(float x,float y,float z)const{return origin+right*x+up*y+forward*z;}
    V whale()const;
};
struct AAssetManager;
void sampleRoom(Scene&);
void setTide(float water,float time,float deep);
void step(Scene&,float dt,V head,V forward);
void mixSea(float submerged,float x,float whale,float glow,int event);
void initGraphics(AAssetManager*);
void prepare(const Scene&);
void render(const Scene&,const float* viewProj,V eye);
void shutdownGraphics();
void drawHands(const Scene&,const float* viewProj,V eye);
void drawRoom(const float*);
void shutdownHands();
