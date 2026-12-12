#include "fauna.h"
#include "light.h"
#include <GLES3/gl3.h>
#include <android/log.h>
#include <stdexcept>
#include <string>
#include "caption.h"

namespace {
Caption caption;
GLuint link(const char* vs,const char* fs){
    GLuint program=glCreateProgram();
    for(GLenum stage:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}){
        GLuint shader=glCreateShader(stage);
        glShaderSource(shader,1,stage==GL_VERTEX_SHADER?&vs:&fs,nullptr);
        glCompileShader(shader);
        GLint ok=0;
        glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(!ok){
            char msg[2048]{};
            glGetShaderInfoLog(shader,sizeof(msg),nullptr,msg);
            __android_log_print(ANDROID_LOG_ERROR,"DeepLetter","Shader %s",msg);
            throw std::runtime_error("shader failed");
        }
        glAttachShader(program,shader);
        glDeleteShader(shader);
    }
    glLinkProgram(program);
    GLint ok=0;
    glGetProgramiv(program,GL_LINK_STATUS,&ok);
    if(!ok){
        char msg[2048]{};
        glGetProgramInfoLog(program,sizeof(msg),nullptr,msg);
        __android_log_print(ANDROID_LOG_ERROR,"DeepLetter","Link %s",msg);
        throw std::runtime_error("link failed");
    }
    return program;
}
float noise(float x,float y,int n){
    x*=n;y*=n;
    int i=int(floorf(x)),j=int(floorf(y));
    auto get=[&](int a,int b){return hash(((i+a)&(n-1))+((j+b)&(n-1))*97+913);};
    float a=ease(x-i),b=ease(y-j);
    return (get(0,0)*(1-a)+get(1,0)*a)*(1-b)+(get(0,1)*(1-a)+get(1,1)*a)*b;
}
GLuint caustics(){
    constexpr int res=256;
    std::vector<unsigned char> map(res*res*4);
    for(int y=0;y<res;++y)for(int x=0;x<res;++x){
        int i=4*(y*res+x);
        float u=float(x)/res,v=float(y)/res;
        float q=8*(u+.078f*noise(u,v,8)),p=8*(v+.071f*noise(v,u,8));
        float min1=99,min2=99;
        for(int j=-1;j<=1;++j)for(int k=-1;k<=1;++k){
            int a=int(q)+k,b=int(p)+j;
            unsigned id=(a&7)+((b&7)<<3);
            float dx=a+.15f+.7f*hash(id+27)-q,dy=b+.15f+.7f*hash(id+126)-p;
            float d=dx*dx+dy*dy;
            if(d<min1){min2=min1;min1=d;}else if(d<min2)min2=d;
        }
        float diff=sqrtf(min2)-sqrtf(min1);
        map[i]=uint8_t(255*expf(-diff*14));
        map[i+1]=uint8_t(255*(.61f*noise(u,v,16)+.27f*noise(u,v,32)+.12f*noise(v,u,64)));
        map[i+2]=uint8_t(255*noise(v,u,64));
        map[i+3]=255;
    }
    GLuint name=0;
    glGenTextures(1,&name);
    glBindTexture(GL_TEXTURE_2D,name);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,res,res,0,GL_RGBA,GL_UNSIGNED_BYTE,map.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    return name;
}
struct Stream : Batch {
    GLuint vao=0,vbo=0,ibo=0;
    void open(){
        glGenVertexArrays(1,&vao);
        glGenBuffers(1,&vbo);
        glGenBuffers(1,&ibo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
        for(int i=0;i<4;++i){
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i,i==3?4:3,GL_FLOAT,GL_FALSE,sizeof(Vertex),
                reinterpret_cast<void*>(i*sizeof(V)));
        }
        glBindVertexArray(0);
    }
    void upload(){
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,data.size()*sizeof(Vertex),data.data(),GL_STREAM_DRAW);
        if(ids.size())glBufferData(GL_ELEMENT_ARRAY_BUFFER,ids.size()*sizeof(unsigned),ids.data(),GL_STREAM_DRAW);
        glBindVertexArray(0);
    }
    void draw()const{
        if(data.empty())return;
        glBindVertexArray(vao);
        if(ids.size())glDrawElements(GL_TRIANGLES,GLsizei(ids.size()),GL_UNSIGNED_INT,nullptr);
        else glDrawArrays(GL_POINTS,0,GLsizei(data.size()));
    }
    void close(){
        glDeleteBuffers(1,&vbo);
        glDeleteBuffers(1,&ibo);
        glDeleteVertexArrays(1,&vao);
        reset();
    }
} sky,whale,body,bells,motes;
GLuint backdrop,skin,halo,texture,resolve,solid;
struct Water {
    GLuint buffer=0,map=0;
    int width=0,height=0;
    void open(int w,int h){
        if(buffer && w==width && h==height)return;
        close();
        width=w;height=h;
        glGenTextures(1,&map);
        glBindTexture(GL_TEXTURE_2D,map);
        glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,w,h);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1,&buffer);
        glBindFramebuffer(GL_FRAMEBUFFER,buffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,map,0);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("water framebuffer");
    }
    void close(){
        glDeleteFramebuffers(1,&buffer);glDeleteTextures(1,&map);
        buffer=0;map=0;
    }
} water;
}
void initGraphics(AAssetManager*){
    backdrop=link(skyVS,skyFS);
    skin=link(animalVS,animalFS);
    std::string opaqueShader=animalFS;
    opaqueShader.insert(opaqueShader.find('\n')+1,"#define SOLID\n");
    solid=link(animalVS,opaqueShader.c_str());
    halo=link(animalVS,moteFS);
    resolve=link(R"(#version 300 es
out vec2 uv;
void main(){
    uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(uv*2.-1.,.5,1.);
}
)",R"(#version 300 es
precision mediump float;
in vec2 uv;
uniform sampler2D background;
out vec4 color;
void main(){color=texture(background,uv);}
)");
    caption.init(link(lineVS,lineFS));
    texture=caustics();
    for(auto p:{&sky,&whale,&body,&bells,&motes})p->open();
    for(int i=0;i<8;++i)sky.data.push_back({{i&1?1.f:-1.f,i&2?1.f:-1.f,i&4?1.f:-1.f},{},{},0,0,0,1});
    for(int k=0;k<3;k++){
        int dx=1<<((k+1)%3),dy=1<<((k+2)%3);
        for(int b:{0,1<<k})sky.quad(b,b+dx,b+dy,b+dx+dy);
    }
    sky.upload();
}
void prepare(const Scene& s){
    whale.reset();body.reset();bells.reset();motes.reset();
    if(!s.ready)return;
    leviathan(s,whale,motes);
    shoal(s,body,motes);
    lanterns(s,bells,motes);
    marineSnow(s,motes);
    whale.upload();body.upload();bells.upload();motes.upload();
}
void render(const Scene& s,const float* vp,V eye){
    glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glClearColor(0,0,0,s.mr?0:1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    if(!s.ready)return;
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,texture);
    V sun=unit(s.forward*.61f-s.right*.37f+up);
    GLint viewport[4]{};
    glGetIntegerv(GL_VIEWPORT,viewport);
    auto apply=[&](GLuint program){
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"vp"),1,GL_FALSE,vp);
        glUniform3f(glGetUniformLocation(program,"eye"),eye.x,eye.y,eye.z);
        glUniform3f(glGetUniformLocation(program,"sun"),sun.x,sun.y,sun.z);
        glUniform4f(glGetUniformLocation(program,"tide"),s.time,s.water-eye.y,s.mr?s.deep:1.f,s.water);
        glUniform1f(glGetUniformLocation(program,"pointScale"),viewport[3]*.67f);
    };
    // Only the diffuse far-field water uses a small intermediate target.
    // Preserve eye-dependent projections and full resolution on silhouettes.
    if(viewport[3]>1200){
        GLint original;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&original);
        water.open(viewport[2]/3,viewport[3]/3);
        glBindFramebuffer(GL_FRAMEBUFFER,water.buffer);
        glBindTexture(GL_TEXTURE_2D,texture);
        glViewport(0,0,water.width,water.height);
        apply(backdrop);
        sky.draw();
        glBindFramebuffer(GL_FRAMEBUFFER,original);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        glUseProgram(resolve);
        glBindTexture(GL_TEXTURE_2D,water.map);
        glBindVertexArray(0);
        glDrawArrays(GL_TRIANGLES,0,3);
        glBindTexture(GL_TEXTURE_2D,texture);
    }else{
        apply(backdrop);
        sky.draw();
    }
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    if(s.mr && !s.inside)drawRoom(vp);
    drawHands(s,vp,eye);
    if(!whale.data.empty()){
        glDisable(GL_BLEND);
        apply(solid);
        whale.draw();
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    apply(skin);
    body.draw();
    glDepthMask(GL_FALSE);
    bells.draw();
    apply(halo);
    glBlendFuncSeparate(GL_ONE,GL_ONE,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    motes.draw();
    caption.draw(s,vp);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glBindVertexArray(0);
    glUseProgram(0);
}
void shutdownGraphics(){
    for(auto p:{&sky,&whale,&body,&bells,&motes})p->close();
    caption.drop();
    water.close();
    for(auto id:{backdrop,skin,halo,resolve,solid})glDeleteProgram(id);
    glDeleteTextures(1,&texture);
}
