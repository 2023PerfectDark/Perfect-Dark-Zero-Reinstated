// Wet-lens displacement inspired by the user's Video Copilot reference.
Texture2D scene : register(t0);
SamplerState waterSampler : register(s0);
cbuffer WaterConstants : register(b1) { float2 inverseSize; };
float heightAt(float2 p,float seed,float trail,bool rain) {
  if(rain){
    // Smooth capillary beads with a narrow draining film behind them.
    p.x+=.018*sin(p.y*3+seed);
    float width=trail>.5?lerp(.12,.75,smoothstep(-1,.85,p.y)):.78;
    float cap=saturate(1-p.x*p.x/(width*width)-(trail>.5?0:p.y*p.y/.64));
    return sqrt(cap)*(trail>.5?smoothstep(-1,-.8,p.y)*smoothstep(1,.65,p.y)*.28:1);
  }
  float wobble=.10*sin(p.y*4.1+seed)+.055*sin(p.y*9.3-seed);
  p.x+=wobble*(trail>.5 ? .5*(1-p.y) : (.6+.4*p.y));
  float angle=atan2(p.y,p.x);
  float radius=.75+.10*sin(3*angle+seed)+.055*cos(5*angle-seed);
  float bead=saturate(1-dot(p,p)/(radius*radius));
  float h=pow(bead,.65);
  if(trail>.5){
    // Match the bead diameter at the head; taper toward the old end.
    float beadWidth=.75+.055*cos(seed);
    float width=lerp(.14,beadWidth,smoothstep(-1,.65,p.y));
    h=pow(saturate(1-p.x*p.x/(width*width)),.8);
    h*=smoothstep(-1,-.8,p.y)*smoothstep(1,.65,p.y)*.55;
  }
  return h;
}

float4 main(float2 uv:TEXCOORD0,
            float4 data:COLOR0,
            float4 pixel:SV_Position):SV_Target0 {
  if(data.b>.5){
    float2 screen=pixel.xy*inverseSize;
    // Resolution-independent soft blur, sampled from the game scene only.
    float2 radius=float2(1.0*inverseSize.x/inverseSize.y,1.0)*lerp(.001,.007,data.r);
    float3 blurred=scene.Sample(waterSampler,screen).rgb*4;
    blurred+=(scene.Sample(waterSampler,screen+float2(radius.x,0)).rgb+scene.Sample(waterSampler,screen-float2(radius.x,0)).rgb+
              scene.Sample(waterSampler,screen+float2(0,radius.y)).rgb+scene.Sample(waterSampler,screen-float2(0,radius.y)).rgb)*2;
    blurred+=scene.Sample(waterSampler,screen+radius).rgb+scene.Sample(waterSampler,screen-radius).rgb+
             scene.Sample(waterSampler,screen+float2(radius.x,-radius.y)).rgb+scene.Sample(waterSampler,screen+float2(-radius.x,radius.y)).rgb;
    return float4(blurred/16,data.a);
  }
  float2 p=uv*2-1;
  float seed=data.r*6.283185;
  bool rain=data.b>.1;
  float h=heightAt(p,seed,data.g,rain);
  float2 grad=float2(heightAt(p+float2(.012,0),seed,data.g,rain)-heightAt(p-float2(.012,0),seed,data.g,rain),
                     heightAt(p+float2(0,.012),seed,data.g,rain)-heightAt(p-float2(0,.012),seed,data.g,rain))/.024;
  float alpha=smoothstep(.005,.09,h)*data.a;
  float2 screen=pixel.xy*inverseSize;
  float2 size=1/max(float2(abs(ddx(uv.x)),abs(ddy(uv.y))),float2(.00001,.00001));
  float3 normal=normalize(float3(-grad*.8,1));
  float2 offset=normal.xy*size*inverseSize*(rain?.22:.42);
  float3 refracted=scene.Sample(waterSampler,screen+offset).rgb;
  float3 reflected=scene.Sample(waterSampler,screen-normal.xy*.065+float2(0,-.08)).rgb;
  float fresnel=(rain?.012:.025)+(rain?.20:.55)*pow(1-normal.z,3);
  float light=pow(saturate(dot(normal,normalize(float3(-.4,-.6,1)))),36);
  float3 result=lerp(refracted,reflected,fresnel);
  result*=rain?(.98+.02*normal.z):(.93+.07*normal.z);
  result+=light*(rain?.07:.12);
  return float4(result,alpha);
}

