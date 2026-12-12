#pragma once
#include "lettering.h"

constexpr char lineVS[]=R"(#version 300 es
out vec2 uv;
uniform vec3 centre,right;
uniform mat4 vp;
void main(){
    vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1)-.5;
    uv=vec2(p.x+.5,.5-p.y);
    vec3 pos=centre+.68*right*p.x+vec3(0.,.06375*p.y,0.);
    gl_Position=vp*vec4(pos,1.);
}
)";
constexpr char lineFS[]=R"(#version 300 es
precision highp float;
uniform sampler2D letters;
uniform vec2 row;
in vec2 uv;
out vec4 color;
void main(){
    vec2 p=vec2(uv.x,(uv.y+row.x)*.125);
    float glyph=texture(letters,p).r;
    float shadow=texture(letters,p-vec2(.002,.004)).r;
    float field=(1.-smoothstep(.18,.49,abs(uv.x-.5)))*(1.-smoothstep(.21,.50,abs(uv.y-.5)));
    float a=row.y*max(glyph,.4*shadow+.39*field);
    vec3 ink=row.x>4.5||row.x<.5?vec3(1.,.88,.60):vec3(.86,.98,1.);
    color=vec4(mix(vec3(.01,.05,.10),ink,glyph)*a,a);
}
)";

struct Caption {
    GLuint program=0,texture=0;
    void init(GLuint shader){
        program=shader;
        std::vector<uint8_t> pixels;
        pixels.reserve(1024*768);
        for(auto r:lettering)pixels.insert(pixels.end(),r>>8,uint8_t(r&255));
        if(pixels.size()!=1024*768)throw std::runtime_error("lettering atlas");
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,1024,768,0,GL_RED,GL_UNSIGNED_BYTE,pixels.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    void draw(const Scene& s,const float* vp){
        auto fade=[](float t,float start,float end){
            return ease((t-start)*1.6f)*ease((end-t)*1.6f);
        };
        float alpha=0;
        int row=0;
        if(s.letter>0){
            row=5+(s.received-1)%3;
            alpha=fade(s.letter,0,4.8f);
        }else if(s.passages==0){
            if(s.passage<0){
                row=s.time<6?0:s.time<14?1:s.time<22?2:3;
                float begin[]={.32f,6,14,22},end[]={5.5f,13.5f,21.5f,29.5f};
                alpha=fade(s.time,begin[row],end[row]);
            }else{
                row=4;
                alpha=fade(s.passage,1,6.5f);
            }
        }
        if(alpha<.003f)return;
        // Fixed to the starting direction, never attached to the head.
        V p=s.world(0,row==0?.028f:row>=5?.17f:.115f,1.06f);
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"vp"),1,GL_FALSE,vp);
        glUniform3f(glGetUniformLocation(program,"centre"),p.x,p.y,p.z);
        glUniform3f(glGetUniformLocation(program,"right"),s.right.x,s.right.y,s.right.z);
        glUniform2f(glGetUniformLocation(program,"row"),float(row),alpha);
        glBindTexture(GL_TEXTURE_2D,texture);
        glDisable(GL_DEPTH_TEST);
        glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        glBindVertexArray(0);
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        glEnable(GL_DEPTH_TEST);
    }
    void drop(){
        glDeleteProgram(program);
        glDeleteTextures(1,&texture);
    }
};
