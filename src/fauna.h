#pragma once
#include "scene.h"

struct Vertex {
    V p,n,c;
    float mat,u,v,alpha;
};
struct Batch {
    std::vector<Vertex> data;
    std::vector<unsigned> ids;
    void reset(){ data.clear();ids.clear(); }
    unsigned start()const{return unsigned(data.size());}
    void quad(unsigned a,unsigned b,unsigned c,unsigned d){
        ids.insert(ids.end(),{a,b,c,c,b,d});
    }
    void grid(unsigned off,int w,int h){
        for(int j=0;j<h;++j)for(int i=0;i<w;++i){
            unsigned k=off+j*(w+1)+i;
            quad(k,k+1,k+w+1,k+w+2);
        }
    }
    void face(V a,V b,V c,V color,float mat=1,float alpha=1){
        V n=unit(cross(b-a,c-a));
        unsigned id=start();
        for(V v:{a,b,c})data.push_back({v,n,color,mat,0,0,alpha});
        ids.insert(ids.end(),{id,id+1,id+2});
    }
    void glow(V p,float width,V color,float alpha,int style=0){
        data.push_back({p,up,color,float(style),width,0,alpha});
    }
};
void leviathan(const Scene&,Batch&,Batch&);
void shoal(const Scene&,Batch&,Batch&);
void lanterns(const Scene&,Batch&,Batch&);
void marineSnow(const Scene&,Batch&);
