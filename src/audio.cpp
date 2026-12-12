#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#ifndef SEA_TEST
#include <aaudio/AAudio.h>
#include <android/log.h>
#endif
namespace {
constexpr int rate=48000;
constexpr float cycle=6.28318530718f;
std::atomic<uint32_t> pose{0},chimes{0};
struct Tone {
    float phase=0;
    float tick(float freq){
        phase+=freq*cycle/rate;
        if(phase>cycle)phase-=cycle;
        return sinf(phase);
    }
};
struct Air{
    uint32_t n=91465;
    float low=0,high=0;
    float tick(float depth){
        n^=n<<13;n^=n>>17;n^=n<<5;
        high+=(int32_t(n)*4.65661287e-10f-high)*(.105f-.086f*depth);
        low+=(high-low)*.003f;
        return high-low;
    }
};
struct Bell{
    Tone tip,glass;
    float freq=0,amp=0,attack=0,rel=.99997f;
    float tick(){
        if(amp<.00002f)return 0;
        attack+=(1-attack)*.004f;
        amp*=rel;
        return amp*attack*(tip.tick(freq)+.23f*glass.tick(freq*2.008f));
    }
};
template<int N>struct Echo{
    float buf[N]{};
    int i=0;
    float y=0;
    float tick(float x){
        y+=(buf[i]-y)*.12f;
        buf[i]=.34f*x+.48f*y;
        i=(i+1)%N;
        return y;
    }
};
struct Mixer{
    Air a,b;
    Tone singing,over,sub,drop;
    Echo<12289> left;
    Echo<18191> right;
    Bell voices[12];
    float sliders[4]={0,.5f,0,0};
    uint64_t sample=0;
    int index=0,note=0;
    Mixer(){b.n=7197602;}
    void play(float f,float g,float release=.999977f){
        Bell& v=voices[index++%12];
        v.freq=f;v.amp=g;v.attack=0;v.rel=release;
    }
    void render(float* dst,int frames){
        unsigned events=chimes.exchange(0);
        if(events&2){play(659.255f,.075f);play(987.766f,.034f);}
        if(events&4){play(587.33f,.061f);play(880,.052f);}
        if(events&8)play(146.832f,.124f,.999988f);
        if(events&16)play(440,.054f);
        unsigned state=pose.load();
        float targets[4]{};
        for(float& f:targets){f=(state&255)/255.f;state>>=8;}
        for(int j=0;j<frames;++j,++sample){
            for(int i=0;i<4;++i)sliders[i]+=(targets[i]-sliders[i])*.0013f;
            auto [depth,pan,whale,warm]=sliders;
            if(sample%86400==0){
                constexpr int scale[]={0,7,12,16,19,12,9,2,0,7,11,14,19,16,14,7};
                int n=scale[note++%16];
                play(146.832f*exp2f(n/12.f),(.028f+.031f*warm)*(1-.59f*whale),.999986f);
            }
            float t=float(sample%(240*rate))/rate;
            float u=float(sample%(8*rate))/(8*rate);
            float sweep=sinf(3.14159f*u);
            float f=86+74*sweep*sweep-17*sinf(cycle*u)+2.7f*sinf(18*t);
            float song=whale*sweep*sweep*(.119f*singing.tick(f)+.038f*over.tick(f*2.006f)+.069f*sub.tick(f*.502f));
            float common=0;
            for(auto& v:voices)common+=v.tick();
            float bub=float(sample%24647)/rate;
            common+=depth*.013f*expf(-22.f*bub)*drop.tick(482+140*sinf(t*.71f)+bub*973);
            float wind=(.103f+.029f*sinf(1.91f*t))*(.49f+.51f*depth);
            float l=common+a.tick(depth)*wind+song*(1-.78f*pan);
            float r=common+b.tick(depth)*wind+song*(.22f+.78f*pan);
            float k=std::min(1.f,float(sample)/11000.f);
            auto limit=[&](float v){return k*v/sqrtf(1+5*v*v);};
            dst[j*2]=limit(l+left.tick(r));
            dst[j*2+1]=limit(r+right.tick(l));
        }
    }
} mixer;
}

void mixSea(float depth,float x,float whale,float glow,int event){
    uint32_t word=0;
    for(float v:{glow,whale,x*.5f+.5f,depth})word=(word<<8)|uint32_t(std::clamp(v,0.f,1.f)*255.f+.5f);
    pose.store(word);
    if(event>0 && event<5)chimes.fetch_or(1u<<event);
}
#ifndef SEA_TEST
namespace {
AAudioStream* stream=nullptr;
aaudio_data_callback_result_t fill(AAudioStream*,void*,void* buffer,int32_t count){
    mixer.render(static_cast<float*>(buffer),count);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
}
void stopAudio(){
    if(!stream)return;
    AAudioStream_requestStop(stream);
    AAudioStream_close(stream);
    stream=nullptr;
}
void startAudio(){
    stopAudio();
    chimes.store(0);
    AAudioStreamBuilder* b=nullptr;
    aaudio_result_t status=AAudio_createStreamBuilder(&b);
    if(status==AAUDIO_OK){
        AAudioStreamBuilder_setSampleRate(b,rate);
        AAudioStreamBuilder_setChannelCount(b,2);
        AAudioStreamBuilder_setUsage(b,AAUDIO_USAGE_GAME);
        AAudioStreamBuilder_setFormat(b,AAUDIO_FORMAT_PCM_FLOAT);
        AAudioStreamBuilder_setPerformanceMode(b,AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
        AAudioStreamBuilder_setDataCallback(b,fill,nullptr);
        status=AAudioStreamBuilder_openStream(b,&stream);
        AAudioStreamBuilder_delete(b);
    }
    if(status==AAUDIO_OK)status=AAudioStream_requestStart(stream);
    __android_log_print(ANDROID_LOG_INFO,"DeepLetter","Audio %s",AAudio_convertResultToText(status));
    if(status!=AAUDIO_OK)stopAudio();
}
#endif
