#include "../src/nightclub_guard_spawn_policy.h"
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
unsigned checks=0;
void Check(bool value,const char* message){
  ++checks;
  if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
}

int main(){
  using namespace pdz_population;
  const Point origin{};
  Check(GuardAhead({0,0,1000},origin,{0,0,1}),"guard in front is eligible for separate occlusion checking");
  Check(!GuardAhead({0,0,-1000},origin,{0,0,1}),"guard behind player is rejected even when hidden");
  Check(!GuardAhead({1000,0,0},origin,{0,0,1}),"sideways guard is not ahead");
  Check(!GuardAhead({0,0,55},origin,{0,0,1}),"capsule touching forward plane is rejected");
  Check(GuardAhead({0,0,55.01f},origin,{0,0,1}),"entire horizontal capsule ahead of plane is eligible");
  Check(GuardAhead({0,5000,1000},origin,{0,0,1})&&GuardAhead({0,-5000,1000},origin,{0,0,1}),
        "front direction is horizontal; floor/occlusion checks are independent");
  Check(GuardAhead({0,0,1000},origin,{0,100,1})&&GuardAhead({0,0,1000},origin,{0,-100,1}),
        "camera pitch does not put a forward guard behind player");
  Check(!GuardAhead({0,0,1000},origin,{0,1,0})&&!GuardAhead({0,0,1000},origin,{0,0,.099f}),
        "degenerate horizontal look direction defers spawning");
  for(unsigned degrees=0;degrees<360;degrees+=15){
    const float angle=float(degrees*3.141592653589793/180.);
    const Point forward{std::sin(angle),0,std::cos(angle)};
    const Point ahead{forward.x*1000,200,forward.z*1000};
    const Point behind{-ahead.x,200,-ahead.z};
    Check(GuardAhead(ahead,origin,forward)&&!GuardAhead(behind,origin,forward),"forward test is rotationally invariant");
    Check(GuardAhead(ahead,origin,{forward.x*100,0,forward.z*100}),"forward vector magnitude is normalized");
  }

  Check(GuardTrailReaches(origin,{-800,0,0},{-800,0,0}),"exact exclusion radius retires spawn");
  Check(!GuardTrailReaches(origin,{-800.01f,0,0},{-800.01f,0,0}),"outside exclusion radius remains pending");
  Check(GuardTrailReaches(origin,{-900,0,0},{900,0,0}),"sweep catches crossing between samples with both endpoints outside");
  Check(GuardTrailReaches(origin,{-1000,0,800},{1000,0,800}),"tangent at exact radius counts as reaching encounter");
  Check(!GuardTrailReaches(origin,{-1000,0,801},{1000,0,801}),"parallel route outside radius does not consume encounter");
  Check(!GuardTrailReaches(origin,{-1500,0,0},{1500,0,0}),"teleport does not retire intervening encounter");
  Check(GuardTrailReaches(origin,{-5000,0,0},{0,0,0}),"teleport destination itself is still visited");
  Check(!GuardTrailReaches(origin,{-900,300,0},{900,300,0}),"passing on another floor preserves encounter");
  Check(!GuardTrailReaches(origin,{-900,-300,0},{900,300,0}),"jump between storeys does not sweep through intermediate floor");
  Check(!GuardTrailReaches(origin,{0,220,0},{0,220,0}),"exact vertical threshold is another storey");
  Check(GuardTrailReaches(origin,{0,219.99f,0},{0,219.99f,0}),"position inside same-floor tolerance retires encounter");

  GuardTraversal progress;
  GuardSpawnQuota first,later;
  first.Initialize(origin,8);
  first.Consume();first.Consume();
  later.Initialize({4000,0,0},3);
  Check(first.Remaining()==6&&later.Remaining()==3,"six pending guards and later encounter have separate quotas");
  progress.Observe(1,{-900,0,0});
  Check(first.Advance(progress)==0&&first.Remaining()==6,"unreached fixed spawn remains pending");
  for(unsigned i=0;i<20;++i){
    (void)GuardAhead(origin,{-900,0,0},{i%2?1.f:-1.f,0,0});
    progress.Observe(1,{-900,0,0});
    Check(first.Advance(progress)==0&&!first.expired,"stationary camera turns cannot consume spawn quota");
  }
  progress.Observe(1,{900,0,0});
  Check(first.Advance(progress)==6&&first.expired&&first.Remaining()==0,"pushing past permanently cancels all six pending guards");
  Check(later.Advance(progress)==0&&later.Remaining()==3,"canceled guards are not transferred to remaining spawn");
  for(unsigned i=0;i<20;++i){
    progress.Observe(1,{-900,0,0});
    progress.Observe(1,{900,0,0});
    first.Initialize({10000,0,0},100);
    Check(first.Advance(progress)==0&&first.Remaining()==0&&first.anchor.x==0&&first.limit==8,
          "backtracking, retries and reinitialization never revive or move expired encounter");
  }
  first.Consume();
  Check(first.Remaining()==0&&later.Remaining()==3,"late consume or actor cleanup cannot refund or transfer canceled quota");
  progress.Observe(1,{4000,0,0});
  Check(later.Advance(progress)==3&&later.Remaining()==0,"later encounter expires only when reached in turn");

  GuardSpawnQuota lateRegistered;
  lateRegistered.Initialize(origin,6);
  Check(lateRegistered.Advance(progress)==6&&lateRegistered.Remaining()==0,"late registration honors retained traversal history");
  progress.Reset();
  Check(!progress.Passed(origin)&&first.Remaining()==0,"clearing traversal alone cannot revive existing expired quota");
  first={};first.Initialize(origin,6);
  Check(first.Advance(progress)==0&&first.Remaining()==6,"new mission explicitly resets both traversal and quota");
  progress.Observe(1,{0,500,0});
  Check(first.Advance(progress)==0,"same XZ on other floor leaves fresh encounter available");
  progress.Observe(2,{0,0,0});
  Check(first.Advance(progress)==6,"any local observer reaching encounter retires it");

  GuardTraversal smallSteps;
  smallSteps.Observe(1,{0,0,-820});
  smallSteps.Observe(1,{0,0,-790});
  Check(smallSteps.Passed(origin),"sub-50cm movement entering exclusion radius retires encounter immediately");
  GuardTraversal compressed;
  GuardSpawnQuota compressedQuota;
  compressedQuota.Initialize(origin,6);
  compressed.Observe(1,{0,0,-820});
  Check(compressedQuota.Advance(compressed)==0,"incremental scan advances past unvisited breadcrumb");
  compressed.Observe(1,{0,0,-790});
  Check(compressedQuota.Advance(compressed)==6,"incremental cursor still observes unstored short movement");
  GuardTraversal independentPlayers;
  independentPlayers.Observe(1,{-1000,0,0});
  independentPlayers.Observe(2,{1000,0,0});
  Check(!independentPlayers.Passed(origin),"two players outside encounter do not create fictitious connecting sweep");
  GuardSpawnQuota nearQuota,farQuota;
  nearQuota.Initialize(origin,6);farQuota.Initialize({5000,0,0},6);
  Check(nearQuota.Advance(independentPlayers)==0&&farQuota.Advance(independentPlayers)==0,
        "each quota can scan same history independently");
  independentPlayers.Observe(1,{0,0,0});
  Check(nearQuota.Advance(independentPlayers)==6&&farQuota.Advance(independentPlayers)==0,
        "incremental cursors consume newly added segments without sharing quota state");
  GuardTraversal slowWalk;
  for(int z=-1000;z<=1000;z+=10)slowWalk.Observe(1,{0,0,float(z)});
  Check(slowWalk.Passed(origin),"many small movements retain a complete traversal trail");

  for(float bad:{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity()}){
    for(unsigned axis=0;axis<3;++axis){
      Point invalid{};
      if(axis==0)invalid.x=bad;if(axis==1)invalid.y=bad;if(axis==2)invalid.z=bad;
      Check(!GuardAhead(invalid,origin,{0,0,1})&&!GuardAhead(origin,invalid,{0,0,1})&&
            !GuardAhead(origin,origin,invalid),"invalid camera/player/guard data defers front check");
      Check(!GuardTrailReaches(invalid,origin,origin)&&!GuardTrailReaches(origin,invalid,origin)&&
            !GuardTrailReaches(origin,origin,invalid),"invalid traversal data cannot erase encounter");
      GuardTraversal invalidTrail;invalidTrail.Observe(1,invalid);invalidTrail.Observe(0,origin);
      Check(!invalidTrail.Passed(origin),"invalid position and zero actor never create visited locations");
      GuardSpawnQuota invalidQuota;invalidQuota.Initialize(invalid,6);
      Check(!invalidQuota.initialized&&invalidQuota.Remaining()==0,"invalid authored anchor cannot grant spawn quota");
    }
  }
  GuardSpawnQuota limits;
  Check(limits.Remaining()==0,"uninitialized quota cannot spawn");
  limits.Initialize(origin,3,100);
  for(unsigned i=0;i<100;++i)limits.Consume();
  Check(limits.Remaining()==0&&limits.spent==3,"already consumed and repeated consume clamp without unsigned underflow");

  GuardTraversal bounded;
  for(size_t i=0;i<GuardTrailLimit;++i)bounded.Observe(1,{100000.f+float(i)*60,0,0});
  Check(!bounded.Passed(origin),"unrelated complete trail does not erase unseen encounter");
  bounded.Observe(1,{100000.f+float(GuardTrailLimit)*60,0,0});
  Check(bounded.Passed(origin),"full bounded history fails closed instead of forgetting cleared areas");
  bounded.Reset();
  Check(!bounded.Passed(origin),"mission reset clears exhausted-history latch");
  for(unsigned actor=1;actor<=4;++actor)bounded.Observe(actor,{100000.f+float(actor)*100,0,0});
  Check(!bounded.Passed(origin),"four active local observers fit the bounded tracker");
  bounded.Observe(5,{100000,0,0});
  Check(bounded.Passed(origin),"unexpected extra observer fails closed rather than spawning behind an untracked player");

  std::cout<<"PASS: "<<checks<<" Nightclub guard progress/front/quota checks\n";
}
