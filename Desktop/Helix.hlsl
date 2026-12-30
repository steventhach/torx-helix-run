struct Blocker {float3 a;float width;float3 b;float pad;};
cbuffer Frame : register(b0){
    row_major float4x4 vp;
    float4 eye;
    float4 status; // motion, hit, time, lite
    float4 bar;
    float4 lightColor;
    row_major float4x4 sun;
    float4 lens; // signed zoom speed, view change shutter, optical centre
    float4 surge; // speed milestone envelope, animation time
    float4 rayInfo,shockLights[4],deckFlashes[6];
    Blocker blockers[54];
};
Texture2D tex:register(t0);
Texture2D rack:register(t1);
Texture2D vault:register(t2);
Texture2D reflection:register(t3);
Texture2D suits[10]:register(t4);
SamplerState wrap:register(s0);
Texture2D<float> sunDepth:register(t14);
SamplerComparisonState compareLight:register(s1);
Texture2D<float> deckVisibility:register(t15);
SamplerState edgeClamp:register(s2);
float visibility(float3 world,float3 n){
    if(status.w>.5)return 1;
    float3 uv=mul(float4(world.xzy,1),sun).xyz;
    if(any(abs(uv.xy)>.99))return 1;
    uv.xy=uv.xy*float2(.5,-.5)+.5;
    float bias=(.00013+.00049*(1-abs(dot(n,normalize(float3(4,3,9))))))*saturate(.17/max(.001,length(sun[0].xyz)));
    float shade=0;
    [unroll]for(int i=-1;i<=1;i+=2)[unroll]for(int j=-1;j<=1;j+=2)
        shade+=sunDepth.SampleCmpLevelZero(compareLight,uv.xy+float2(i,j)*.00053,uv.z-bias);
    return shade*.25;
}
struct InVert {float3 p:POSITION;float3 n:NORMAL;float3 col:COLOR;};
struct Pixel {float4 sv:SV_Position;float3 w:TEXCOORD0;float3 n:NORMAL;float3 rgb:COLOR;};
Pixel geometry(InVert v){
    Pixel p;float3 xyz=v.p;
    if(eye.w>.5){
        float deckHeight=atan2(v.p.y,10.25+v.p.x)*1.23;
        xyz.z=2*deckHeight-v.p.z;
    }
    p.sv=mul(float4(xyz.xzy,1),vp);p.n=v.n;p.w=v.p;p.rgb=v.col;return p;
}
float3 lit(float3 n,float3 v,float3 l,float3 color,float3 base,float gloss){
    float3 h=normalize(v+l);
    return color * (base*saturate(dot(l,n)) + gloss*(.16+base*.54)*pow(saturate(dot(n,h)),44));
}
// Finite shadow ray from the deck to the key spotlight. Minimize the
// distance to each segment on the plane perpendicular to the ray.
// A widening penumbra approximates the finite radius of the emitter.
float capsuleLight(float3 origin,float3 dir,float lengthToLight,Blocker item){
    float3 offset=item.a-origin;
    float3 axis=item.b-item.a;
    float3 perp=axis-dir*dot(axis,dir);
    float u=saturate(-dot(offset,perp)/max(dot(perp,perp),1e-7));
    float3 delta=offset+u*axis;
    float along=clamp(dot(delta,dir),0,lengthToLight);
    float separation=length(delta-dir*along)-item.width;
    float penumbra=.007+along*.015;
    return smoothstep(-penumbra,penumbra,separation);
}
float keyVisibility(float3 origin,float3 delta){
    float distanceToLight=length(delta);
    float3 dir=delta/distanceToLight;
    float transmittance=1;
    [loop]for(int i=0;i<4;i++){
        Blocker spine=blockers[i*12];
        if(spine.width==0)continue;
        float3 offset=(spine.a+spine.b)*.5-origin;
        float3 closest=offset-dir*clamp(dot(offset,dir),0,distanceToLight);
        if(dot(closest,closest)>2.25)continue;
        [loop]for(int j=0;j<12;j++){
            transmittance=min(transmittance,capsuleLight(origin,dir,distanceToLight,blockers[i*12+j]));
            if(transmittance<.005)return 0;
        }
    }
    [loop]for(int k=0;k<int(rayInfo.y);k++)
        transmittance=min(transmittance,capsuleLight(origin,dir,distanceToLight,blockers[48+k]));
    return transmittance;
}
float3 fixture(float3 delta,float3 n,float3 v,float3 base,float gloss,float3 power,float falloff){
    float d2=max(.001,dot(delta,delta));
    float att=saturate(1-d2*falloff);
    return lit(n,v,delta*rsqrt(d2),power,base,gloss)*att*att/(1.2+d2);
}
float4 surface(Pixel p):SV_Target{
    float3 n=normalize(p.n);
    float3 q=eye.xyz-p.w; float d=length(q);float3 v=q/max(.0001,d);
    float3 base=p.rgb;
    float3 pos=p.w;
    // The deck uses the helix height below. Skip floor geometry in the reflection pass.
    if(eye.w>.5&&base.z<0&&base.z>-1.5)discard;
    float2 radial=pos.xy+float2(10.25,0);
    float r=length(radial)-10.25;
    float angle=atan2(radial.y,radial.x);
    float s=angle*10.25;
    float x=abs(s-bar.x);
    [branch]if(base.z< -2.5&&base.z> -3.5){
        float3 backdrop=vault.Sample(wrap,float2(.32+angle*.477465,.55-pos.z*.025)).rgb;
        return float4(backdrop*backdrop*.96+float3(.004,.009,.012),1);
    }
    if(eye.w>.5&&pos.z<s*.12+.018)discard;
    float2 uv=float2(r*.366,(s+status.x)*.328);
    float2 noiseUV=pos.xy*float2(.7,.57)+pos.z*.47;
    float detail=tex.Sample(wrap,noiseUV*2.43).r;
    float shadow=eye.w>.5?1:visibility(pos,n);
    float3 bounce=0;
    float gloss=.36;
    float ambient=1;
    float mx=max(base.x,max(base.y,base.z));
    float3 emission=mx>.93?base*.87:float3(0,0,0);
    bool panel=base.z< -1.5&&base.z> -2.5;
    bool floorPanel=base.z<-.5&&base.z>-1.5;
    float3 backlight=float3(.82,1.1,1.19);
    if(base.z< -5.5){
        float2 st=base.xy;
        // Explicit gradients keep fine stitching stable across silhouettes.

        float2 dx=ddx(st)*.65,dy=ddy(st)*.65;
        float3 dye;
        if(base.z> -6.5)dye=suits[0].SampleGrad(wrap,st,dx,dy).rgb;
        else if(base.z> -7.5)dye=suits[1].SampleGrad(wrap,st,dx,dy).rgb;
        else if(base.z> -8.5)dye=suits[2].SampleGrad(wrap,st,dx,dy).rgb;
        else if(base.z> -9.5)dye=suits[3].SampleGrad(wrap,st,dx,dy).rgb;
        else if(base.z> -10.5)dye=suits[4].SampleGrad(wrap,st,dx,dy).rgb;
        else if(base.z> -11.5)dye=suits[5].SampleGrad(wrap,st,dx,dy).rgb;
        else if(base.z> -12.5)dye=suits[6].SampleGrad(wrap,st,dx,dy).rgb;
        else if(base.z> -13.5)dye=suits[7].SampleGrad(wrap,st,dx,dy).rgb;
        else if(base.z> -14.5)dye=suits[8].SampleGrad(wrap,st,dx,dy).rgb;
        else dye=suits[9].SampleGrad(wrap,st,dx,dy).rgb;
        base=dye*dye;
        emission=base*(.35+.9*pow(max(dye.r,max(dye.g,dye.b)),4));
        gloss=.115;
        if(p.rgb.z< -10.5){
            float3 l=normalize(float3(.61,.46,.87));
            float3 soft=saturate((dot(n,l)+float3(.56,.40,.35))/float3(1.56,1.4,1.35));
            float3 albedo=pow(max(dye,.001),2.24);
            float3 face=albedo*(.48+.59*soft)*(.71+.29*shadow);
            face+=float3(.08,.14,.175)*pow(1-saturate(abs(dot(n,v))),3);
            face+=.009*pow(saturate(dot(n,normalize(l+v))),33);
            return float4(face,1);
        }
        float fibre=sin(st.x*5321)*sin(st.y*3764);
        base*=1+.085*fibre*saturate(2.8-d);
        gloss=.10+.17*saturate(dye.b*1.7);
        emission*=.93;
    }else if(floorPanel){
        // Filter the deck at grazing angles, where fine scratches span less than a pixel.
        float surfaceGrain=tex.SampleBias(wrap,uv,.82).r;
        float abrasion=tex.SampleBias(wrap,uv*float2(.812,2.1),1.25).r;
        float wet=clamp(.40+2.5*(surfaceGrain-.247)+1.40*(abrasion-.247),.12,.81);
        base=float3(.033,.038,.041)*clamp(.77+3.12*(surfaceGrain-.247),.40,1.31);
        float contact=.50+.5*shadow;
        float2 screenUV=p.sv.xy*bar.zw;
        // Ripples follow the deck instead of changing randomly from pixel to pixel.
        float flow=(s+status.x)*.328;
        float ripple=.0015*sin(flow*6.2831853+r*1.81)+.0008*sin(r*4.1-flow*12.566371);
        float2 reflUV=screenUV+float2(ripple*.57,ripple);
        float3 mirror=reflection.SampleLevel(edgeClamp,reflUV,lerp(1.45,.35,wet)).rgb;
        // Approximate water's dielectric response at the viewing angle.
        float grazing=1-saturate(dot(n,v));
        float fresnel=.035+.965*grazing*grazing*grazing;
        if(status.w<.5)bounce=mirror*wet*(.50+fresnel*.68)*saturate(1.55-abs(s)*.082);
        else {
            float3 backdrop=vault.Sample(wrap,float2(.32+angle*.477465,.55-pos.z*.025)).rgb;
            bounce=backdrop*backdrop*wet*.31;
        }
        float led=exp(-abs(abs(r)-3.115)*6.9)*(.25+wet);
        float phase=frac(s/8-rayInfo.w*1.25+(r>0?.38:0));
        float rail=smoothstep(.06,.21,phase)*(1-smoothstep(.38,.51,phase));
        float3 tint=lerp(float3(.78,.31,.034),float3(.045,.29,.61),smoothstep(.19,.295,phase));
        tint=lerp(tint,float3(.16,.44,.084),smoothstep(.34,.415,phase));
        bounce+=lerp(float3(.185,.042,.003),tint,rail)*led*(1+surge.x*.5);
        bounce+=lightColor.rgb*.11*exp(-x*2.92)*wet;
        bounce+=float3(.066,.109,.132)*wet*pow(saturate(sin(r*3.3+.95+ripple*31)),10)*(.22+fresnel);
        if(status.w<.5){
            // Integrate the narrow dividers over the projected pixel footprint.
            // A distant divider becomes fainter instead of blinking off between pixels.
            float laneDistance=abs(r-clamp(round(r/1.42),-1,1)*1.42);
            float footprint=max(.001,fwidth(r));
            float coverage=max(0,min(.013,laneDistance+footprint*.5)
                                -max(-.013,laneDistance-footprint*.5))/footprint;
            base=lerp(base,float3(.095,.127,.14),coverage);
            bounce*=1-.57*coverage;
        }
        base*=contact;bounce*=contact;gloss=.35*wet;
    }else if(panel){
        float3 rackTex=rack.Sample(wrap,float2(angle*6.366198,-pos.z*.479)).rgb;
        base=rackTex*rackTex*.47;
        emission=base*base*11.63;
        gloss=.18;
    }else if(base.z< -3.5){
        float3 coolant=base.z< -4.5?float3(.44,.79,.87):float3(1.71,.486,.024);
        float fluid=.21+.51*pow(abs(n.z-.53),2)+.037*sin(r*47+status.z*6);
        fluid+=.28*pow(saturate(dot(n,normalize(float3(.28,-.64,-.4)))),6);
        float spark=pow(saturate(5.6*(detail-.139)),7);
        emission=coolant*(1.24*fluid+1.1*spark)+pow(saturate(n.z),9)*float3(.91,.95,.97);
        float wave=pow(saturate(.5+.5*sin(r*7.7-status.z*19+detail*3)),4);
        emission+=base.y*float3(.19,.87,3.12)*(.26+wave+.38*(1-abs(dot(n,v))));
        base=coolant*.21;gloss=.82;
    }else {
        if(base.g>base.r*1.36&&base.g>.44)emission=base*(base.b>2?.87:.42);
        base*=clamp(.96+3*(detail-.25),.64,1.36);
        if(r< -3.29||r>3.5)ambient=.57;
    }
    // Wet reflections retain the per-material albedo and emission, including individual
    // sparks, but their roughness blurs fine direct lighting and atmospheric detail.
    [branch]if(eye.w>.5){
        float facing=.20+.55*saturate(dot(n,normalize(float3(.42,.25,.87))));
        float haze=saturate(d*.019);
        return float4(lerp(base*facing+emission,float3(.042,.073,.084),haze*.48),1);
    }
    if(p.rgb.z>=0&&mx<.048&&abs(r)<3.8){
        gloss=.067;
        float3 h=normalize(v+normalize(float3(.26,.66,.81)));
        float satin=pow(saturate(dot(n,h)),14);
        emission+=float3(.033,.038,.045)*satin;
    }
    float3 light=base*float3(.19,.226,.24);
    light+=lit(n,v,normalize(float3(.41,-.22,1.13)),float3(.83,.92,1.03),base,gloss*.8);
    light+=lit(n,v,normalize(float3(-.57,.48,.12)),float3(.33,.68,.78),base,gloss);
    light+=lit(n,v,normalize(float3(1.1,.82,.11)),float3(1.09,.73,.39),base,gloss);
    float3 lr=normalize(float3(-.15,bar.x-s,bar.y-pos.z+.12*s)+.001);
    float l=1/(1+x*x+pow(abs(pos.z-.12*s-bar.y),2));
    light+=lightColor.rgb*l*(.34*base+.013)*(.22+saturate(dot(n,lr)));
    float rim=pow(saturate(1-abs(dot(n,v))),3);
    light+=rim*(float3(.079,.138,.164)+base*.27);
    float keyShadow=1;
    [branch]if(status.w<.5&&abs(s)<16&&abs(r)<6.8){
        float3 keyDelta=float3(-2.65,2.65,5.7)-pos;
        float cone=smoothstep(.68,.91,dot(normalize(keyDelta),normalize(float3(-2.65,2.35,5.2))));
        [branch]if(floorPanel&&rayInfo.x>.5&&abs(s)<7.5&&abs(pos.z-s*.12)<.09){
            float2 coords=float2(r/6.4+.5,s/15+.5);
            keyShadow=lerp(deckVisibility.SampleLevel(edgeClamp,coords,0),1,smoothstep(6.75,7.5,abs(s)));
        }
        light+=fixture(keyDelta,n,v,base,gloss,float3(52,78,92),.0055)*cone*keyShadow;
        float3 farDelta=float3(-1.5,8.3,6.1)-pos;
        float pool=smoothstep(.78,.96,dot(normalize(farDelta),normalize(float3(1.8,1.3,5.3))));
        light+=fixture(farDelta,n,v,base,gloss,float3(66,55,38),.007)*pool;
        light+=fixture(float3(3.85,-.9,2.55)-pos,n,v,base,gloss,float3(12.8,6.25,2.14),.018);
        light+=fixture(float3(-3.85,-.15,2.9)-pos,n,v,base,gloss,float3(2.1,7.65,12.4),.019);
        // Local spill travels with the electrical front. No fullscreen flash.
        [unroll]for(int lane=0;lane<4;lane++){
            float4 arc=shockLights[lane];
            float3 offset=pos-arc.xyz;
            float glow=saturate(1-dot(offset,offset)*.58);
            float occlusion=floorPanel?lerp(.38,1,keyShadow):(.58+.42*shadow);
            float spill=arc.w*glow*glow*occlusion;
            emission+=spill*float3(.009,.071,.213)*(.42+rim*1.45);
            if(floorPanel)bounce+=spill*float3(.013,.04,.089)*(.27+gloss);
        }
        if(floorPanel){
            // Analytic local spill from the strongest active spark events.
            // Only the wet receiver is shaded, with no fullscreen flash.
            [unroll]for(int i=0;i<6;i++){
                float4 flash=deckFlashes[i];
                float2 delta=pos.xy-flash.xy;
                float pool=saturate(1-dot(delta,delta)*2.6);
                float3 tint=flash.w<0?float3(.12,.40,.86):float3(1.18,.52,.13);
                bounce+=tint*(abs(flash.w)*pool*pool)*(.21+gloss)*lerp(.56,1,keyShadow);
            }
            bounce*=lerp(.59,1,keyShadow);
        }
        else if(!panel){
            float edge=pow(saturate(1-abs(dot(v,n))),2.55);
            light+=edge*(float3(.085,.35,.51)*saturate(dot(n,normalize(keyDelta))+.15)
                +float3(.42,.187,.065)*saturate(n.x*.87+n.y*.38));
        }
    }
    if(!panel&&!floorPanel&&p.rgb.z>=0&&mx>.105&&abs(r)<3.2&&pos.z-s*.12>.06){
        float3 refdir=reflect(-v,n);
        float bands=pow(saturate(sin(3.1*refdir.x+refdir.z*1.7)),10);
        float3 steel=(.003+.058*bands+.23*rim)*backlight;
        light+=steel*clamp(detail*4,.75,1.32)*saturate(.39+refdir.z);
        light+=float3(.92,.63,.26)*pow(saturate(dot(refdir,normalize(float3(-1,.43,-.6)))),18);
        light*=.59+.53*saturate(pos.z-s*.12);
    }
    float3 c=light*.49*ambient+bounce+emission;
    if(floorPanel)c*=.76+.24*keyShadow;
    c*=.64+.36*shadow;
    float fog=saturate(1-exp(-d*d*.00097));
    float3 atmosphere=float3(.042,.073,.084);
    float shaft=0;
    [unroll]for(int i=0;i<4;++i){
        float t=5.4+i*3.78;
        float3 w=eye.xyz-v*t;
        float chord=sin(.85*w.x+.54*w.y-.72*w.z);
        shaft+=saturate((d-t)*.52)*pow(saturate(chord),11)*.028;
    }
    float mist=0;
    [branch]if(status.w<.5&&d>5){
        [unroll]for(int k=0;k<3;k++){
            float t=5+k*3.66;
            float3 xy=eye.xyz-v*t;
            float3 f=xy*float3(1.7,1.1,2.74)+status.z*float3(.14,-.23,.081);
            float swirl=sin(f.x+sin(f.y+f.z))+cos(f.z+.5*f.x-sin(f.y*1.8));
            float layer=saturate(1.22-abs(xy.z-1.03-.35*sin(f.x*.7))*1.36);
            mist+=layer*saturate((d-t)*.82)*saturate(.33+.26*swirl)*.032;
        }
    }
    float plume=saturate(1-abs(pos.z-1.2)*.33)*saturate((d-9)*.21)*(.5+.5*sin(.8*pos.x+.34*status.z));
    return float4(lerp(c,atmosphere,fog*.76)+backlight*(mist+shaft+plume*.041),1);
}
struct Screen {float4 p:SV_Position;float2 uv:TEXCOORD;};
Screen screenVertex(uint i:SV_VertexID){
    Screen f;f.uv=float2((i<<1)&2,i&2);f.p=float4(f.uv*float2(2,-2)+float2(-1,1),0,1);return f;
}
// Sample at constant world-space density on the spiral. The primary pass
// and its reflections can use one visibility value per patch of deck.
float traceDeck(Screen f):SV_Target{
    float along=(f.uv.y-.5)*15;
    float radialDistance=10.25+(f.uv.x-.5)*6.4;
    float3 p=float3(cos(along/10.25)*radialDistance-10.25,
                    sin(along/10.25)*radialDistance,along*.12+.01);
    float3 delta=float3(-2.65,2.65,5.7)-p;
    if(dot(normalize(delta),normalize(float3(-2.65,2.35,5.2)))<.68)return 1;
    return keyVisibility(p,delta);
}
float aaLuma(float3 rgb){
    float y=dot(rgb,float3(.2126,.7152,.0722));
    return sqrt(y/(.24+y));
}
// Fast approximate anti-aliasing with offsets in source pixels, so the
// upscaled build filters at scene resolution. HUD draws after this pass.
float3 filterEdges(float2 uv,float3 center){
    float2 px=bar.zw;
    float3 topLeft=tex.SampleLevel(wrap,uv-px*.5,0).rgb;
    float3 topRight=tex.SampleLevel(wrap,uv+float2(.5,-.5)*px,0).rgb;
    float3 bottomLeft=tex.SampleLevel(wrap,uv+float2(-.5,.5)*px,0).rgb;
    float3 bottomRight=tex.SampleLevel(wrap,uv+px*.5,0).rgb;
    float nw=aaLuma(topLeft),ne=aaLuma(topRight);
    float sw=aaLuma(bottomLeft),se=aaLuma(bottomRight);
    float mid=aaLuma(center);
    float low=min(mid,min(min(nw,ne),min(sw,se)));
    float high=max(mid,max(max(nw,ne),max(sw,se)));
    float contrast=high-low;
    [branch]if(contrast<max(.033,.102*high))return center;
    float2 direction=float2((sw+se)-(nw+ne),(nw+sw)-(ne+se));
    float reduce=max(.014,(nw+ne+sw+se)*.019);
    direction=clamp(direction/(min(abs(direction.x),abs(direction.y))+reduce),-4,4)*px;
    float3 nearMean=.5*(tex.SampleLevel(wrap,uv-direction*.16,0).rgb
                        +tex.SampleLevel(wrap,uv+direction*.16,0).rgb);
    float3 wideMean=.5*nearMean+.25*(tex.SampleLevel(wrap,uv-direction*.375,0).rgb
                                    +tex.SampleLevel(wrap,uv+direction*.375,0).rgb);
    float wideLuma=aaLuma(wideMean);
    float3 alongEdge=(wideLuma<low||wideLuma>high)?nearMean:wideMean;
    // Handle point highlights where the directional estimate is nearly zero.
    float variation=abs(mid-(nw+ne+sw+se)*.25);
    float pointFade=saturate(variation/max(.001,contrast)-.35)*.51;
    float3 subpixel=(topLeft+topRight+bottomLeft+bottomRight)*.25;
    return lerp(lerp(center,alongEdge,.87),subpixel,pointFade);
}
float4 finish(Screen f):SV_Target{
    float2 uv=f.uv;
    float3 c=tex.SampleLevel(wrap,uv,0).rgb;
    [branch]if(rayInfo.z>.5)c=filterEdges(uv,c);
    if(status.w<.5&&lightColor.w>=0){
        float3 halo=(tex.SampleLevel(wrap,uv,2.4).rgb*.35+tex.SampleLevel(wrap,uv,4.1).rgb*.55+tex.SampleLevel(wrap,uv,5.65).rgb*.52);
        c+=max(halo-.26,0)*.196;
    }
    float2 coord=(uv-.5)*2;
    float dist=dot(coord,coord);
    c*=1-.19*dist*(1-status.w);
    // Limit the streak to the periphery. HUD is composited after this pass.
    [branch] if(abs(lens.x)>.008){
        float2 ray=uv-lens.zw;
        float radius=length(ray*float2(1.16,1));
        float rim=smoothstep(.18,.64,radius);
        float energy=rim*abs(lens.x);
        float2 stepUV=-ray*(.0065*lens.x*rim);
        float3 streak=0;
        [unroll] for(int j=1;j<=6;j++)
            streak+=tex.SampleLevel(wrap,uv+stepUV*j,0).rgb*(7-j);
        streak/=21;
        c=lerp(c,streak,.82*energy);
        c*=1-.27*energy;
        c+=float3(.025,.055,.067)*energy*saturate(dot(streak,float3(.21,.72,.07))*2.7);
        c*=1-lens.y*(.31+.4*rim);
    }
    // A single feathered burst, with streaks restricted to the wings of the frame.
    [branch] if(surge.x>.001){
        float2 ray=uv-float2(.5,.43);
        float edge=smoothstep(.245,.52,abs(ray.x));
        float angle=atan2(ray.y,abs(ray.x)+.001)*15.5;
        float seed=frac(sin(floor(angle)*38.13)*1127.43);
        float taper=1-smoothstep(.013,.089,abs(frac(angle)-.5));
        float sweep=frac(length(ray)*1.15-surge.y*(1.33+.32*seed)+seed);
        float beam=taper*smoothstep(.16,.88,sweep)*(1-smoothstep(.88,1,sweep));
        float3 tint=lerp(float3(1,.41,.098),float3(.28,.8,1),step(.47,seed));
        c+=edge*surge.x*tint*(.036+beam*.48);
    }
    c+=(max(status.y,0)*float3(.24,.012,.019)+max(-status.y,0)*float3(.009,.085,.245))*smoothstep(.18,1.85,dist);
    c=max(c-.005,0);
    c=saturate((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14));
    // Luma-weighted contrast, slightly cooler shadows and warm highlights.
    float luma=dot(c,float3(.2126,.7152,.0722));
    float shadows=1-smoothstep(.045,.42,luma);
    float highlights=smoothstep(.46,.95,luma);
    c*=lerp(float3(.81,.91,.96),float3(1,1,1),1-shadows);
    c*=lerp(float3(1,1,1),float3(1.038,1.01,.975),highlights);
    c=saturate(lerp(c,c*c*(3-2*c),status.w>.5?.055:.115));
    return float4(lightColor.w>.5?c:pow(c,1/2.2),1);
}
