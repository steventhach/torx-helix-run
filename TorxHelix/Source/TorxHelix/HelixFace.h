#pragma once
#include "HelixMesh.h"
namespace helix {
// Landmarks on the neutral panel of each 1774 by 887 expression sheet, measured in pixels.
struct Portrait {float mid, half, chin, lips, nose, eyes, brow, hairline, top, jaw, cheek;};
constexpr Portrait identity[]={
    {231,83,307,252,212,171,146,84,16,.94f,1},
    {229,92,334,277,239,190,160,87,22,1.01f,1.02f},
    {230,89,320,254,216,164,139,66,25,1.06f,1.02f},
    {222,83,343,293,254,197,167,86,15,.86f,.945f},
    {229,110,348,284,235,173,140,52,8,.89f,.97f}
};
inline Expression expression(double now,int id,float effort,float impact,float fold,float air){
    float t=float(now);
    float period=3.18f+.19f*id;
    float since=float(std::fmod(now+period*2+.363*id,period));
    auto lid=[](float q){return ease(q/.067f)*(1-ease((q-.068f)/.103f));};
    float blink=lid(since-1.64f),other=lid(since-1.648f);
    float breath=.5f+.5f*std::sin(t*(4.3f+id*.15f));
    return {sat(blink+.88f*impact),sat(other+.82f*impact),
        sat(.11f+.18f*breath+.32f*effort+.44f*impact+.11f*air),
        sat(.22f+.35f*fold+.18f*air+.55f*impact+.14f*effort),
        .065f*breath,sat(.12f+.22f*effort+.43f*impact+.21f*fold)};
}
inline float bell(float v,float center,float scale){float t=(v-center)/scale;return std::exp(-t*t);}
inline void skinNeck(Geo& m,int id,V base,V end,V side){
    auto ref=identity[id];V up=(end-base).unit(),fwd=up.cross(side).unit();
    int sides=m.lite?10:36;
    for(int j=0;j<=5;j++)for(int k=0;k<=sides;k++){
        float a=k*tau/sides,t=j*.2f;
        V normal=side*std::sin(a)+fwd*std::cos(a);
        float w=(id>=3?.055f:.062f)+.007f*std::abs(2*t-1)+.004f*bell(std::abs(std::sin(a)),.55f+.32f*t,.13f);
        auto index=m.size();
        m.add(blend(base,end,t)+normal*w,normal,{(ref.mid-std::sin(a)*ref.half*.47f)/1774,(ref.chin+8+6*t)/887,-11.f-id});
        if(j&&k)m.face(index-sides-2,index-1,index,index-sides-1);
    }
}
inline void sculptHead(Geo& m,int id,V chin,V crown,V side,Expression pose){
    const Portrait& f=identity[id];V axis=(crown-chin).unit(),forward=axis.cross(side).unit();
    // Chin to crown, in normalized height, front/back depth, jaw width and vertical UV.
    struct Row {float t,w,front,back,pixel;};
    const Row shape[]={
        {-.018f,.006f,.078f,-.06f,f.chin+4},{.006f,.033f,.106f,.009f,f.chin},
        {.049f,.049f,.111f,.044f,f.chin-10},{.114f,.066f,.108f,.073f,mix(f.lips,f.chin,.34f)},
        {.159f,.072f,.112f,.084f,f.lips+5},{.181f,.074f,.113f,.089f,f.lips},
        {.206f,.077f,.113f,.093f,f.lips-8},{.258f,.082f,.111f,.097f,f.nose+8},
        {.292f,.086f,.109f,.102f,f.nose},{.34f,.088f,.107f,.106f,mix(f.nose,f.eyes,.32f)},
        {.4f,.088f,.104f,.11f,f.eyes+12},{.449f,.087f,.101f,.112f,f.eyes},
        {.485f,.087f,.102f,.113f,f.eyes-11},{.535f,.088f,.109f,.114f,f.brow},
        {.61f,.089f,.11f,.111f,mix(f.brow,f.hairline,.39f)},
        {.729f,.089f,.105f,.106f,f.hairline},{.823f,.083f,.091f,.092f,mix(f.hairline,f.top,.35f)},
        {.912f,.066f,.062f,.071f,mix(f.hairline,f.top,.71f)},
        {.973f,.036f,.031f,.039f,f.top+6},{1,.001f,.001f,.001f,f.top}};
    const int n=m.lite?14:m.portrait?64:32,sub=m.lite?1:m.portrait?4:2;
    const int height=(int(sizeof(shape)/sizeof(shape[0]))-1)*sub;
    for(int rear=0;rear<2;rear++){
        auto begin=m.size();
        for(int j=0;j<=height;j++){
            int index=(std::min)(j/sub,height/sub-1);
            auto a=shape[index],b=shape[index+1];
            float u=float(j-index*sub)/sub;
            float z=mix(a.t,b.t,u),row=mix(a.pixel,b.pixel,u);
            float width=mix(a.w,b.w,u)*mix(f.jaw,f.cheek,ease(z*3));
            float depth=mix(a.front,b.front,u),back=mix(a.back,b.back,u);
            for(int i=0;i<=n;i++){
                float angle=tau*(.5f*i/n-.25f),x=std::sin(angle),y=std::cos(angle);
                float lateral=x*width*.942f,dz=0;
                float jawTip=.080f*(1-ease((z+.02f)/.27f));
                float d=jawTip+(rear?(-back-jawTip)*y:(depth-jawTip)*y)*.945f;
                float sampleX=f.mid-x*(1.017f+.055f*y)*f.half*(width/(.089f*f.cheek));
                float sampleY=row;
                if(id==3&&row<85)sampleY=mix(60,85,sat((row-50)/35));
                if(!rear){
                    float ax=std::abs(x),orbit=bell(ax,.423f,.218f);
                    float lid=orbit*bell(z,.449f,.061f);
                    float blink=x<0?pose.left:pose.right;
                    float corner=bell(ax,.34f,.16f)*bell(z,.177f,.055f);
                    float lip=bell(z,.18f,.035f)*bell(x,0,.36f);
                    float nose=bell(x,0,.135f);
                    float cheek=bell(ax,.59f,.22f)*bell(z,.32f,.114f);
                    d+=y*(.019f*nose*bell(z,.307f,.062f)+.011f*nose*bell(z,.4f,.139f)
                        +.008f*bell(ax,.156f,.081f)*bell(z,.284f,.038f)
                        +.007f*cheek+.005f*lip-.005f*lid+.004f*orbit*bell(z,.541f,.052f)
                        -.005f*bell(ax,.46f,.16f)*bell(z,.192f,.075f));
                    float jaw=1-ease((z-.15f)/.046f);
                    dz-=.011f*jaw*pose.jaw*y;
                    d-=.004f*jaw*pose.jaw;
                    dz+=.011f*corner*pose.smile+.0035f*cheek*pose.squint;
                    lateral+=.006f*corner*pose.smile*x;
                    dz-=pose.brow*.006f*bell(z,.53f,.042f)*bell(ax,.304f,.256f);
                    // Upper and lower eyelids converge on the same line; preserve the canthi.
                    float eyelid=ease((ax-.12f)/.15f)*(1-ease((ax-.59f)/.17f));
                    float closure=eyelid*sat(blink+.23f*pose.squint);
                    dz+=closure*(.442f-z)*.228f*std::exp(-std::pow((z-.449f)/.058f,4.f));
                    d+=.0018f*lid*closure;
                    float edge=ease((ax-.78f)/.22f);
                    sampleX=sampleX+edge*x*f.half*(id==3?.098f:.045f);
                }else{
                    // Follow the fade at the nape and the darker sides of the hairstyle.
                    sampleX=f.mid+x*.53f*f.half;
                    sampleY=f.chin+6+3*x;
                }
                V pos=blend(chin,crown,z)+side*lateral+forward*d+axis*dz;
                auto k=m.size();
                V uv={sampleX/1774.f,sampleY/887.f,-11.f-id};
                if(rear&&id!=2){
                    constexpr float centers[]={494,506,508,479,510};
                    uv={(centers[id]+x*width*348)/1672.f,(117-91*z)/941.f,-6.f-id};
                }else if(rear)uv={(228+x*45)/1774.f,(33+14*z)/887.f,-11.f-id};
                m.add(pos,axis,uv);
                if(i&&j){
                    auto h=k-n-1;
                    if(rear)m.face(h-1,h,k,k-1);else m.face(h-1,k-1,k,h);
                }
            }
        }
        for(int j=0;j<=height;j++)for(int i=0;i<=n;i++){
            auto k=begin+j*(n+1)+i;
            V across=m.vertices[k+(i<n)].pos-m.vertices[k-(i>0)].pos;
            V vertical=m.vertices[k+(j<height?n+1:0)].pos-m.vertices[k-(j?n+1:0)].pos;
            V normal=vertical.cross(across).unit()*(rear?-1.f:1.f);
            m.vertices[k].normal=normal;
        }
    }
}
// Quadratic guide ribbons with a rounded cross-section and tapered ends.
inline void strand(Geo& m,V a,V b,V c,V lateral,float w,V color,int steps=6){
    V last=lateral;
    for(int k=0;k<=steps;k++){
        float t=float(k)/steps;
        V ab=blend(a,b,t),bc=blend(b,c,t),p=blend(ab,bc,t),tangent=(bc-ab).unit();
        V side=(last-tangent*tangent.dot(last)).unit();
        V out=tangent.cross(side).unit();
        last=side;
        auto q=m.size();
        float width=w*(1-.94f*t*t);
        for(int j=-1;j<=1;j++){
            m.add(p+side*(width*j)+out*(j?0:width*.38f),
                (out+side*(j*.8f)).unit(),color*(j? .73f:1.22f));
        }
        if(k)for(int j=0;j<2;j++)m.face(q+j-3,q+j-2,q+j+1,q+j);
    }
}
inline float scatter(int i){
    unsigned x=unsigned(i+511)*747796405u+2891336453u;
    x=((x>>((x>>28u)+4u))^x)*277803737u;
    return ((x>>22u)^x)%10000*.0001f;
}
inline void hairStyle(Geo& m,int id,V head,V axis,V side,V forward,const Drape& sim,float cycle){
    bool buzz=id==2,pony=id==3,bun=id==4;
    int n=m.lite?15:m.portrait?72:36;
    V black=buzz?V{.024f,.016f,.014f}:V{.012f,.012f,.018f};
    // Skull cap cut high over the temples and low at the nape.
    auto scalp=[&](float a,float u){
        float x=std::sin(a),y=std::cos(a);
        float hairline=-.71f+.54f*ease((y+.71f)/.68f)+.75f*ease((y+.10f)/.58f)+.053f*y;
        if(y>0)hairline+=.036f*std::sin(a*5);
        if(pony||bun)hairline-=.018f;
        if(buzz)hairline+=.087f;
        float angle=mix(hairline,1.569f,u);
        float r=std::cos(angle);
        return head+axis*(.123f*std::sin(angle)-.007f)+side*(x*r*.0865f)+forward*(y*r*.108f);
    };
    for(int j=0;j<=9;j++)for(int i=0;i<=n;i++){
        float a=tau*i/n;V p=scalp(a,j/9.f);
        auto q=m.size();m.add(p,(p-head).unit(),black*(.62f+.74f*scatter(i)));
        if(i&&j)m.face(q-n-2,q-1,q,q-n-1);
    }
    int hairs=m.lite?0:m.portrait?360:74;
    for(int i=0;i<hairs;i++){
        float eye=2*scatter(4*i)-1,depth=scatter(4*i+1),variation=scatter(4*i+2);
        V tint=black*(.75f+1.21f*variation);
        float azimuth=tau*scatter(i*4+3);
        if(buzz){
            V p=scalp(azimuth,depth);
            V dir=(p-head).unit();
            strand(m,p,p+dir*.005f,p+dir*.004f+side*.004f,forward,.0018f,tint,2);
        }else if(pony||bun){
            V a=scalp(azimuth,.02f+.05f*depth);
            V mid=scalp(azimuth,.58f+.22f*depth);
            V b=head-forward*.105f+axis*(pony?.066f:-.034f)+side*(eye*.025f);
            strand(m,a,mid*1.61f-(a+b)*.305f,b,side,.0017f+variation*.0015f,tint,8);
        }else{
            float h=1-eye*eye;
            V a=head+side*(eye*.071f)+axis*(.050f+.011f*h)+forward*(.082f-.125f*depth)*(.58f+h*.42f);
            V b=a+axis*((id==0?.095f:.075f)*(.57f+h*.43f)+variation*.015f)+forward*(id==0?.027f:-.009f)+side*(.009f+.004f*eye);
            V c=a+axis*((id==0?.037f:.067f)*h+.017f*variation)+side*(id==0?.029f:.009f*eye)+forward*(id==0?-.111f:-.052f);
            strand(m,a,b,c,side,(i%5?.0018f:.0065f)*(.7f+variation*.55f),tint,9);
        }
    }
    if(bun){
        V knot=head-forward*.112f-axis*.044f;
        m.oval(knot,.069f,.052f,.058f,black,axis,side);
        for(int i=0;i<hairs/3;++i){
            float a=tau*scatter(i),b=a+2.4f;
            V start=side*std::cos(a)+axis*std::sin(a);
            V end=side*std::cos(b)+axis*std::sin(b);
            strand(m,knot+start*.054f,knot+(start+end)*.106f-forward*.109f,knot+end*.055f,start,.0034f,black*(1+scatter(i+12)),8);
        }
    }
    if(pony){
        auto point=[&](int j){return sim.lock[j].p;};
        for(int j=1;j<=10;j++){
            float thickness=.043f*(1.22f-.088f*j);
            m.lathe(point(j-1),point(j),thickness,thickness*.88f,black,{{0,1.15f},{1,1}},m.lite?7:14);
        }
        for(int i=0;i<hairs/2;i++){
            float theta=tau*scatter(i),r=.031f+.022f*scatter(i+257);
            V normal=side*std::cos(theta)+axis*std::sin(theta);
            V prev=point(0)+normal*.026f;
            for(int j=2;j<=10;j+=2){
                V end=point(j)+normal*(r*(1.19f-.056f*j))+axis*(.006f*std::sin(theta+cycle+j));
                if(j==10)end=end-forward*(scatter(i+123)*.095f);
                strand(m,prev,point(j-1)+normal*(r*(1.38f-.067f*j)),end,normal.cross(forward),.0031f,black*(1+scatter(i+66)),3);
                prev=end;
            }
        }
    }
}
} // namespace helix
