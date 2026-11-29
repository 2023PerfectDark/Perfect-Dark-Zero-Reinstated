#pragma once
#include <algorithm>
#include <cmath>
#include <initializer_list>

// Native translation of uenify's MIT-licensed CodePen KxzKVd keyframes.
// See resources/achievement/LICENSE.txt. Times and easing match the Pen;
// animation is driven by wall time, never guest simulation ticks or FPS.
namespace pdz_achievement {
inline constexpr float AnimationSeconds=10.5f;
inline constexpr float CycleSeconds=12.f;
struct Key {float at,value;};
inline float Ease(float x,bool inOut=false) {
 x=std::clamp(x,0.f,1.f);
 const float x1=inOut?.42f:.25f,y1=inOut?0.f:.1f,x2=inOut?.58f:.25f;
 auto bezier=[](float t,float a,float b){const float u=1-t;return 3*u*u*t*a+3*u*t*t*b+t*t*t;};
 float lo=0,hi=1;
 for(int i=0;i<18;++i){const float t=(lo+hi)*.5f;if(bezier(t,x1,x2)<x)lo=t;else hi=t;}
 return bezier((lo+hi)*.5f,y1,1.f);
}
inline float Track(float p,std::initializer_list<Key> keys,bool inOut=false) {
 auto prev=keys.begin();
 if(p<=prev->at)return prev->value;
 for(auto next=prev+1;next!=keys.end();prev=next++)
  if(p<next->at)return prev->value+(next->value-prev->value)*Ease((p-prev->at)/(next->at-prev->at),inOut);
 return prev->value;
}
struct Frame {
 float width{},bannerAlpha{},circleX{},circleScale{},circleAlpha{},circleColor{};
 float pulseScale{},pulseAlpha{},delayedPulseScale{},delayedPulseAlpha{};
 float trophyAlpha{},trophyCos{},xboxAlpha{},textY{},textAlpha{},rareAlpha{};
 int rareFrame{};
};
inline Frame Sample(float age) {
 if(!std::isfinite(age)||age<0||age>=AnimationSeconds)return {};
 const float p=age/AnimationSeconds*100.f;
 Frame f;
 f.width=Track(p,{{0,75},{11,75},{24,355},{85,355},{89,75},{100,75}});
 f.bannerAlpha=Track(p,{{0,0},{2,0},{4,1},{89,1},{90,0},{100,0}});
 f.circleX=Track(p,{{0,0},{11,0},{24,-140},{85,-140},{89,0},{100,0}});
 f.circleScale=Track(p,{{0,.1f},{1,.1f},{4,1.1f},{5,1},{94,1},{96,1.1f},{98,.1f},{100,.1f}});
 f.circleAlpha=Track(p,{{0,0},{1,0},{5,1},{98,1},{99,0},{100,0}});
 f.circleColor=Track(p,{{0,0},{11,0},{24,1},{85,1},{89,0},{100,0}});
 auto pulseScale=[](float t){return Track(t,{{0,0},{5,1},{10,1},{90,0},{95,1},{100,1}});};
 auto pulseAlpha=[](float t){return t<0?0.f:Track(t,{{0,0},{2,1},{5,.8f},{6,0},{90,0},{92,1},{95,.8f},{96,0},{100,0}});};
 f.pulseScale=pulseScale(p);f.pulseAlpha=pulseAlpha(p);
 const float delayed=(age-.1f)/AnimationSeconds*100.f;
 f.delayedPulseScale=pulseScale(delayed);f.delayedPulseAlpha=pulseAlpha(delayed);
 f.trophyAlpha=Track(p,{{0,0},{20,0},{24,1},{90,1},{95,0},{100,0}});
 const float rotate=Track(std::fmod(age,6.f)/6.f*100.f,{{0,0},{50,360},{100,0}});
 f.trophyCos=std::cos(rotate*3.14159265358979323846f/180.f);
 f.xboxAlpha=Track(p,{{0,1},{19,1},{23,0},{90,0},{95,1},{100,1}});
 f.textY=Track(p,{{0,85},{20,85},{25,0},{79,0},{84,-115},{100,-115}});
 f.textAlpha=Track(p,{{0,0},{20,0},{25,1},{79,1},{84,0},{100,0}});
 // CSS uses a discrete 147-frame strip, a 2-second delay, and a separate
 // 10-second ease-in-out opacity animation. Do not crossfade sprite frames.
 f.rareFrame=age<2.f?146:age>=9.4f?146:std::clamp(int((age-2.f)/7.4f*147),0,146);
 f.rareAlpha=age<=2.f?0.f:Track(age/10.f*100.f,{{20,1},{90,1},{95,0},{100,0}},true);
 return f;
}
}
