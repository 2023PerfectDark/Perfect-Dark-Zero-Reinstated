#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>
struct PPCContext;
namespace pdz_dance {
inline constexpr uint32_t Achievement = 0x10050;
struct Motion {float side{},height{},yaw{},pitch{},roll{};bool reward{};};
struct State {
 double phase=0,still=0;float gain=0;bool awarded=false;
 Motion Step(float dt,float speed,bool eligible,bool firstPerson) {
  if(!std::isfinite(dt)||dt<=0||dt>.1f||!std::isfinite(speed)){still=0;gain=0;return {};}
  if(!eligible){still=0;gain=0;phase=0;return {};}
  still=speed<3.f?still+dt:0;
  const bool reward=!awarded&&still>=10.;if(reward)awarded=true;
  // Keep rocking while standing still as well as walking. Movement only
  // resets the ten-second reward countdown; it does not enable the dance.
  const float target=firstPerson?1.f:0.f;
  gain+=(target-gain)*(1.f-std::exp(-dt*5.f));
  phase=std::fmod(phase+dt*2.6,6.283185307179586);
  const float side=float(std::sin(phase))*gain;
  const float height=float(std::sin(2*phase))*gain;
  constexpr float radians=3.14159265358979323846f/180.f;
  // Translation alone was almost invisible against the distant club walls.
  // Add a small presentation-only figure eight and lean, never input yaw.
  return {side*2.f,height*.65f,side*1.1f*radians,
          height*.45f*radians,side*.6f*radians,reward};
 }
};
// Applied after native camera construction and normal breathing. Keep the
// focus distance and an orthonormal basis; no state feeds back into aiming.
inline bool RotateView(const Motion& motion,const float eye[3],float look[3],float up[3]) {
 if(motion.yaw==0&&motion.pitch==0&&motion.roll==0)return false;
 float forward[3],right[3],vertical[3];float length2=0;
 for(unsigned i=0;i<3;++i){forward[i]=look[i]-eye[i];length2+=forward[i]*forward[i];}
 if(!std::isfinite(length2)||length2<1.f)return false;
 const float length=std::sqrt(length2);for(auto& v:forward)v/=length;
 right[0]=up[1]*forward[2]-up[2]*forward[1];
 right[1]=up[2]*forward[0]-up[0]*forward[2];
 right[2]=up[0]*forward[1]-up[1]*forward[0];
 const float rightLength=std::sqrt(right[0]*right[0]+right[1]*right[1]+right[2]*right[2]);
 if(!std::isfinite(rightLength)||rightLength<.001f)return false;
 for(auto& v:right)v/=rightLength;
 vertical[0]=forward[1]*right[2]-forward[2]*right[1];
 vertical[1]=forward[2]*right[0]-forward[0]*right[2];
 vertical[2]=forward[0]*right[1]-forward[1]*right[0];
 const float cy=std::cos(motion.yaw),sy=std::sin(motion.yaw);
 const float cp=std::cos(motion.pitch),sp=std::sin(motion.pitch);
 const float cr=std::cos(motion.roll),sr=std::sin(motion.roll);
 for(unsigned i=0;i<3;++i){
  const float horizontal=forward[i]*cy+right[i]*sy;
  look[i]=eye[i]+(horizontal*cp+vertical[i]*sp)*length;
  up[i]=(vertical[i]*cp-horizontal*sp)*cr+(right[i]*cy-forward[i]*sy)*sr;
 }
 return true;
}
bool Eligible(PPCContext& ctx,uint8_t* base,uint32_t player);
void Register();
void Award();
bool Unlocked();
}
