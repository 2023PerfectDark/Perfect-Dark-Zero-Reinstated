#include "achievement_animation.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
using namespace pdz_achievement;
bool Near(float a,float b){return std::abs(a-b)<.002f;}
int main(){
 const auto start=Sample(0);
 assert(Near(start.width,75)&&start.circleAlpha==0&&start.bannerAlpha==0);
 const auto open=Sample(2.625f);
 assert(Near(open.width,355)&&Near(open.circleX,-140));
 assert(Near(open.textAlpha,1)&&Near(open.textY,0));
 assert(Near(open.trophyAlpha,1)&&Near(open.xboxAlpha,0));
 const auto closing=Sample(9.345f);
 assert(Near(closing.width,75)&&Near(closing.circleX,0));
 assert(Near(closing.textAlpha,0));
 assert(Sample(2.f).rareAlpha==0);
 assert(Sample(2.001f).rareFrame==0&&Sample(2.001f).rareAlpha>.99f);
 assert(Sample(2.f+7.4f/147.f+.001f).rareFrame==1);
 assert(Sample(9.39f).rareFrame==146);
 assert(Sample(9.5f).rareAlpha<.001f);
 assert(Sample(10.5f).circleAlpha==0&&Sample(11.9f).bannerAlpha==0);
 assert(Sample(std::numeric_limits<float>::quiet_NaN()).width==0);
 assert(CycleSeconds>=11.676735f); // Let the complete original rare chime finish.
 // All display rates sample the same wall-time curve; no quantization,
 // speed multiplier, or interpolation of adjacent rare sprite frames.
 for(int rate:{30,60,144,240,480})for(int tick=0;tick<12*rate;++tick){
  const auto f=Sample(float(tick)/rate);
  assert(f.width>=0&&f.width<=355.002f);
  assert(f.circleAlpha>=0&&f.circleAlpha<=1);
  assert(f.bannerAlpha>=0&&f.bannerAlpha<=1);
  assert(f.textAlpha>=0&&f.textAlpha<=1);
  assert(f.rareFrame>=0&&f.rareFrame<147);
 }
 std::cout<<"Achievement animation keyframe/rate tests passed\n";
}
