#pragma once
// The distance field texture is periodic. The two layers travel independently,
// so shafts, silver skin and the surface stay in the same lighting space.
constexpr char skyVS[]=R"(#version 300 es
layout(location=0) in vec3 pos;
uniform mat4 vp;
uniform vec3 eye;
out vec3 ray;
void main(){
    ray=pos;
    gl_Position=vp*vec4(eye+pos*43.,1.);
}
)";
constexpr char skyFS[]=R"(#version 300 es
precision highp float;
in vec3 ray;
uniform vec3 sun;
uniform vec4 tide;
uniform sampler2D tex;
out vec4 color;
void main(){
    vec3 d=normalize(ray);
    float t=tide.x;
    float s=max(dot(d,sun),0.);
    float height=clamp(.32+.83*d.y,0.,1.);
    // Blue attenuation, with a distant cyan wedge under the sun.
    vec3 sea=mix(vec3(.004,.018,.071),vec3(.014,.36,.51),height*height);
    sea+=vec3(.014,.22,.225)*s*s*s;
    float pool=pow(s,19.);
    vec2 uv=d.xz/(.075+abs(d.y));
    vec2 adv=vec2(.015,.006)*t;
    vec2 n=texture(tex,uv*.21+adv).gb-.5;
    vec3 glass=texture(tex,uv*.30-adv+n*.095).rgb;
    vec3 foam=texture(tex,uv*.54+adv+n*.1).rgb;
    float mask=smoothstep(.12,.64,d.y);
    float glare=(glass.y*.83+foam.z*.72+glass.r*.35)*(.26+.8*pool);
    sea+=vec3(.34,.59,.55)*glare*mask;
    sea+=vec3(.59,.42,.31)*pow(s,63.)*(.65+foam.y*.72);
    // Shafts converge at a point above the viewer.
    vec2 az=d.xz-sun.xz*d.y/sun.y;
    float spread=max(length(az),.03);
    vec2 q=az/spread;
    float a=texture(tex,q*.38+vec2(t*.006,.35)).g;
    float b=texture(tex,q*1.3-vec2(.12,t*.003)).z;
    float shaft=.18*a*a+.095*b*b;
    sea+=vec3(.57,.96,1.)*shaft*(.14+.86*s*s)*smoothstep(-.62,.20,d.y);
    float floorLight=texture(tex,d.xz/(.1+abs(d.y))*.33+adv*.22).r;
    sea+=vec3(.005,.046,.068)*floorLight*smoothstep(.2,.95,-d.y);
    // In passthrough the virtual waterline intersects a shallow cylinder.
    float h=tide.y-d.y*1.34+.026*sin(16.*d.x+t*2.)+.018*sin(24.*d.z-t*1.3);
    float edge=exp(-abs(h)*72.);
    float mr=.55*smoothstep(-.054,.025,h)+.18*edge;
    float alpha=mix(mr,1.,tide.z);
    color=vec4((sea+vec3(.42,.92,.94)*edge*(1.-tide.z))*alpha,alpha);
}
)";
constexpr char animalVS[]=R"(#version 300 es
layout(location=0) in vec3 p;
layout(location=1) in vec3 norm;
layout(location=2) in vec3 pigment;
layout(location=3) in vec4 data;
uniform mat4 vp;
uniform vec3 eye;
uniform float pointScale;
out vec3 N,base,world;
out vec4 info;
void main(){
    gl_Position=vp*vec4(p,1.);
    gl_PointSize=clamp(pointScale*data.y/max(.12,gl_Position.w),1.,310.);
    N=norm;
    base=pigment;
    world=p;
    info=data;
}
)";
constexpr char animalFS[]=R"(#version 300 es
precision highp float;
in vec3 N,base,world;
in vec4 info;
uniform vec3 eye,sun;
uniform vec4 tide;
uniform sampler2D tex;
out vec4 color;
void main(){
    vec3 v=eye-world;
    float dist=max(.0001,length(v));
    v/=dist;
    vec3 n=normalize(N);
    float t=tide.x;
    float lit=clamp(dot(n,sun),0.,1.);
    float edge=1.-abs(dot(v,n));
    float rim=edge*edge*edge;
    float mat=info.x;
    float alpha=info.w;
    vec3 c=base;
    if(mat<1.5){
        vec2 uv=world.xz*.135-world.y*vec2(.05,.12);
        vec2 adv=vec2(.013,.006)*t;
        float light=texture(tex,uv+adv).r;
        light*=.27+.9*texture(tex,uv*1.45-adv).g;
        if(mat<.5){
            // Patches of mottled blue skin, ventral pleats and barnacle flecks.
            vec2 q=info.yz;
            vec3 mottles=texture(tex,q*vec2(.42,1.32)).rgb;
            vec3 grain=texture(tex,q*vec2(2.9,7.6)).rgb;
            float fold=cos(q.y*128.+.6*sin(q.x*2.2));
            float throat=smoothstep(.08,.44,-n.y)*(1.-smoothstep(5.7,8.3,q.x));
            float fleck=smoothstep(.79,.93,grain.b)*smoothstep(.48,.64,mottles.b);
            c*=.55+.33*mottles.g+.33*grain.g+throat*(.15*fold-.14);
            c+=vec3(.15,.26,.27)*fleck;
            c+=vec3(.24,.35,.32)*light*(.13+.87*lit);
            c*=.51+.55*lit;
            c+=vec3(.07,.38,.43)*rim*(.46+lit);
        }else {
            float spec=pow(max(dot(reflect(-sun,n),v),0.),14.);
            c=c*(.61+.36*lit+.21*light)+vec3(.45,.61,.71)*spec+vec3(.13,.31,.35)*rim;
        }
        float fog=1.-exp(-.080*max(0.,dist-1.));
        c=mix(c,vec3(.014,.18,.29)+vec3(.01,.14,.16)*max(0.,-v.y),fog);
    }else if(mat<2.5){
        // Comb-like channels radiate down the jelly's bell.
        float a=info.y,u=info.z;
        float folds=cos(20.*a+u*1.7);
        float veins=pow(max(0.,cos(10.*a+.32*sin(u*7.+t))),14.);
        float wave=.5+.5*cos(11.*u-3.9*t);
        float rimlight=exp(-abs(.91-u)*47.);
        float crown=exp(-u*u*15.);
        float glow=.07+.07*folds+.65*rim+veins*(.19+.23*wave)+.5*rimlight+.34*crown;
        c=mix(c,vec3(.94,1.,1.),clamp(glow-.16,0.,1.));
        c*=.63+.75*glow;
        alpha*=clamp(.105+glow*.71,0.,1.);
    }else if(mat<3.5){
        c*=.83+.18*sin(info.y*28.-t*4.);
        alpha*=.82+.17*cos(info.y*13.+t*3.);
    }
#ifdef SOLID
    color=vec4(c,1.);
#else
    float under=smoothstep(-.045,.02,tide.w-world.y);
    if(mat>.5)alpha*=mix(under,1.,tide.z);
    alpha*=smoothstep(.07,.24,dist);
    if(alpha<.004)discard;
    color=vec4(c*alpha,alpha);
#endif
}
)";
constexpr char moteFS[]=R"(#version 300 es
precision highp float;
in vec3 base,world;
in vec4 info;
uniform vec4 tide;
uniform vec3 eye;
out vec4 color;
void main(){
    vec2 uv=gl_PointCoord*2.-1.;
    float d2=dot(uv,uv);
    if(d2>=1.)discard;
    float p=info.x;
    float g=exp(-d2*(p<.5?4.9:6.7));
    if(p>.5)g+=exp(-d2*57.)*1.8;
    if(p>1.5){
        float r=sqrt(d2);
        g=.09*g+.60*exp(-abs(r-.84)*29.)+.93*exp(-88.*dot(uv+vec2(.38,.51),uv+vec2(.38,.51)));
    }
    float a=info.w*mix(smoothstep(-.03,.04,tide.w-world.y),1.,tide.z);
    a*=smoothstep(.1,.36,length(eye-world));
    color=vec4(g*a*base,min(1.,g*a));
}
)";
