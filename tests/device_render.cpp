// Offscreen HMD GPU test, using synthetic stereo depth and hand data.
// Include the production reprojector here so the fixture can supply its input.
#include "depth.cpp"
#include "scene.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <chrono>
#include <cstdio>
#include <cstring>

void mixSea(float,float,float,float,int){}
namespace {
constexpr V head{};
constexpr float dt=1.f/90;
int eyeNumber=0;
bool virtualDesk=false;
GLuint sampleTex=0;
}
void drawRoom(const float* vp){ if(virtualDesk)drawDepth(vp,eyeNumber); }
namespace {
bool mockScene(Scene& s) {
    // A frontoparallel surface 0.45 m from the wearer, spanning all pixels.
    constexpr int size=512;
    auto& d=depth;
    if(!d.setup(176,176))return false;
    glGenTextures(1,&sampleTex);
    glBindTexture(GL_TEXTURE_2D_ARRAY,sampleTex);
    glTexStorage3D(GL_TEXTURE_2D_ARRAY,1,GL_R32F,size,size,2);
    std::vector<float> plane(size*size*2,1-.09f/.45f);
    glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,0,size,size,2,GL_RED,GL_FLOAT,plane.data());
    glBindTexture(GL_TEXTURE_2D_ARRAY,0);
    d.images.resize(1);
    d.images[0].image=sampleTex;
    d.image.nearZ=.09f;
    for(int i=0;i<2;++i){
        auto& v=d.image.views[i];
        v.pose.orientation.w=1;
        v.pose.position.x=i?.032f:-.032f;
        v.fov={-.87f,.87f,.87f,-.87f};
    }
    d.available=true;
    for(int k=0;k<4;++k)sampleRoom(s);
    bool ok=s.reefs.size()==24*18;
    for(auto point:s.reefs)if(fabsf(point.z+.456f)>.001f)ok=false;
    std::printf("%s depth feedback points=%zu\n",ok?"PASS":"FAIL",s.reefs.size());
    return ok;
}
bool checkGL(const char* name) {
    GLenum error=glGetError();
    if (error==GL_NO_ERROR) return true;
    std::fprintf(stderr,"FAIL %s GL error 0x%x\n",name,error);
    return false;
}

struct Context {
    EGLDisplay display=EGL_NO_DISPLAY;
    EGLContext context=EGL_NO_CONTEXT;
    EGLSurface buffer=EGL_NO_SURFACE;
    bool open() {
        display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (display==EGL_NO_DISPLAY || !eglInitialize(display,nullptr,nullptr) ||
            !eglBindAPI(EGL_OPENGL_ES_API)) return false;
        EGLint spec[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,
            EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
        EGLConfig config;
        EGLint count=0;
        if (!eglChooseConfig(display,spec,&config,1,&count) || count!=1) return false;
        EGLint size[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};
        buffer=eglCreatePbufferSurface(display,config,size);
        if (buffer==EGL_NO_SURFACE) return false;
        EGLint version[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
        context=eglCreateContext(display,config,EGL_NO_CONTEXT,version);
        return context!=EGL_NO_CONTEXT && eglMakeCurrent(display,buffer,buffer,context);
    }
    ~Context() {
        if (display==EGL_NO_DISPLAY) return;
        eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        if (context!=EGL_NO_CONTEXT) eglDestroyContext(display,context);
        if (buffer!=EGL_NO_SURFACE) eglDestroySurface(display,buffer);
        eglTerminate(display);
    }
};

struct Image {
    std::vector<uint8_t> pixels;
    int clear=0, opaque=0, peak=0, low=255;
    double luma=0,centreX=0;
    uint32_t hash=2166136261u;
    bool read(int width,int height,bool transparent) {
        pixels.resize(width*height*4);
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        for (size_t i=0;i<pixels.size();i+=4) {
            const auto* p=&pixels[i];
            clear+=p[3]<240;
            if(p[3]==255)++opaque;
            {
                int v=std::max({p[0],p[1],p[2]});
                peak=std::max(peak,v);
                low=std::min(low,v);
                luma+=.213*p[0]+.715*p[1]+.072*p[2];
                centreX+=(i/4)%width;
            }
            for (int k=0;k<4;++k) hash=(hash^p[k])*16777619u;
        }
        luma/=width*height;
        centreX/=std::max(1,opaque);
        return peak-low>20 && luma>0.2 && (transparent ? clear>500 : opaque==width*height);
    }
    int hiddenBy(const Image& mask) const {
        int n=0;
        for (size_t i=3;i<pixels.size();i+=4) n+=pixels[i]==255 && mask.pixels[i]<8;
        return n;
    }
    int changed(const Image& other) const {
        int count=0;
        for (size_t i=0;i<pixels.size();i+=4) {
            int diff=0;
            for (int k=0;k<3;++k) diff+=std::abs(int(pixels[i+k])-int(other.pixels[i+k]));
            count+=diff>42;
        }
        return count;
    }
};
struct Pair { Image eye[2]; };

struct Stereo {
    int w,h;
    GLuint fb[2]{},tex[2]{},depth[2]{};
    bool open() {
        glGenFramebuffers(2,fb);
        glGenTextures(2,tex);
        glGenRenderbuffers(2,depth);
        for (int i=0;i<2;++i) {
            glBindFramebuffer(GL_FRAMEBUFFER,fb[i]);
            glBindTexture(GL_TEXTURE_2D,tex[i]);
            glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,w,h);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex[i],0);
            glBindRenderbuffer(GL_RENDERBUFFER,depth[i]);
            glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,w,h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth[i]);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) return false;
        }
        glBindTexture(GL_TEXTURE_2D,0);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        return checkGL("eye FBO");
    }
    ~Stereo() {
        glDeleteFramebuffers(2,fb);
        glDeleteTextures(2,tex);
        glDeleteRenderbuffers(2,depth);
    }
    bool frame(Scene& s,Pair* capture=nullptr) const {
        setTide(s.water,s.time,s.deep);
        prepare(s);
        V z=s.inside?unit(V{0,-.42f,1}):unit(V{0,.14f,1});
        V right=unit(cross(up,z));
        constexpr float n=.032f,f=100.f;
        constexpr float b=(n+f)/(n-f),d=2*n*f/(n-f);
        V x=right*(1.22f*h/w),y=cross(z,right)*1.22f;
        bool ok=true;
        for (int i=0;i<2;++i) {
            V eye=head+right*(i?.032f:-.032f);
            const float vp[]={x.x,y.x,b*z.x,-z.x,x.y,y.y,b*z.y,-z.y,x.z,y.z,b*z.z,-z.z,
                -dot(x,eye),-dot(y,eye),d-b*dot(z,eye),dot(z,eye)};
            glBindFramebuffer(GL_FRAMEBUFFER,fb[i]);
            glViewport(0,0,w,h);
            eyeNumber=i;
            render(s,vp,eye);
            GLenum discard=GL_DEPTH_ATTACHMENT;
            glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&discard);
            if (capture) ok=capture->eye[i].read(w,h,s.mr&&!s.inside) && ok;
            glBindFramebuffer(GL_FRAMEBUFFER,0);
        }
        return ok;
    }
    bool inspect(Scene& s,const char* name,Pair& result,const Pair* behind=nullptr) const {
        bool ok=frame(s,&result);
        auto& l=result.eye[0];auto& r=result.eye[1];
        ok=checkGL(name) && l.hash!=r.hash && ok;
        int changed=0;
        if(behind){
            changed=std::min(behind->eye[0].changed(l),behind->eye[1].changed(r));
            ok=ok && changed>320;
        }
        std::printf("%s %-12s luma=%.1f/%.1f range=%d..%d changed=%d L/R=%08x/%08x\n",
            ok?"PASS":"FAIL",name,l.luma,r.luma,l.low,l.peak,changed,l.hash,r.hash);
        return ok;
    }
    bool benchmark(Scene& s) const {
        // Time full stereo frame completion, including simulation and GPU
        // work. No pixel readback, XR compositor, head tracking or vsync.
        constexpr int count=30;
        using Clock=std::chrono::steady_clock;
        for (int i=0;i<6;++i) frame(s);
        glFinish();
        Pair confirmation;
        if(!frame(s,&confirmation)||!checkGL("native-size"))return false;
        auto start=Clock::now();
        for (int i=0;i<count;++i) {if(virtualDesk)sampleRoom(s);step(s,dt,head,{0,0,-1});frame(s);glFinish();}
        double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count()/count;
        bool ok=checkGL("timing");
        std::printf("%s stereo %-6s %dx%d/eye %d frames mean=%.3f ms/pair (glFinish)\n",
                    ok?"PASS":"FAIL",s.inside?"whale":virtualDesk?"depth":"MR",w,h,count,ms);
        return ok;
    }
};


void advance(Scene& s,float seconds){
    int count=int(seconds*90);
    while(count--)step(s,dt,head,{0,0,-1});
}
bool validate(Scene& s,Scene& whale){
    Stereo test{648,600};
    if(!test.open())return false;
    Pair words,rise,mr,hand,depthTest,ocean,after,fallback;
    s.mr=true;
    advance(s,3);
    bool ok=test.inspect(s,"title",words);
    advance(s,3);
    ok=test.inspect(s,"waterline",rise,&words)&&ok;
    advance(s,12);
    ok=test.inspect(s,"lanterns",mr,&rise)&&ok;
    ok=mockScene(s)&&checkGL("depth-capture")&&ok;
    virtualDesk=true;
    ok=test.inspect(s,"depth",depthTest,&mr)&&ok;
    virtualDesk=false;
    auto h=s;
    Hand& palm=h.hands[0];
    palm.active=true;palm.palmUp=up;
    palm.joints[0]={0,-.225f,-.38f};
    palm.joints[1]={0,-.27f,-.32f};
    for(int j=2;j<=5;j++)palm.joints[j]=palm.joints[0]+V{.015f*j,0,-.01f*j};
    for(int i=0;i<4;i++)for(int j=0;j<5;j++)
        palm.joints[6+i*5+j]=palm.joints[0]+V{.021f*(i-1.5f),.003f*j,-.022f*j};
    advance(h,1);
    ok=test.inspect(h,"palm",hand,&mr)&&h.keeper==0&&ok;
    whale=s;
    whale.reefs.clear();
    advance(whale,26);
    ok=test.inspect(whale,"whale",ocean,&mr)&&whale.inside&&ok;
    Scene out=whale;
    advance(out,24);
    ok=test.inspect(out,"return",after,&ocean)&&!out.inside&&ok;
    out.mr=false;
    ok=test.inspect(out,"noMR",fallback,&after)&&ok;
    return ok;
}
}
int main(){
    std::setvbuf(stdout,nullptr,_IONBF,0);
    Context ctx;
    if(!ctx.open())return 1;
    std::printf("%s | %s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
    initGraphics(nullptr);
    Scene s,whale;
    bool ok=checkGL("init")&&validate(s,whale);
    if(ok){
        for(int k:{9,10,12}){
            Stereo t{216*k,200*k};
            if(!t.open())return 1;
            virtualDesk=false;
            ok=t.benchmark(s)&&ok;
            virtualDesk=true;
            ok=t.benchmark(s)&&ok;
            virtualDesk=false;
            ok=t.benchmark(whale)&&ok;
        }
    }
    stopDepth();
    glDeleteTextures(1,&sampleTex);
    shutdownHands();shutdownGraphics();
    ok=checkGL("shutdown")&&ok;
    std::puts(ok?"PASS all checks":"FAIL renderer test");
    return ok?0:1;
}
