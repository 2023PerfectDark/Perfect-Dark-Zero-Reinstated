// Included after the social helpers. Only the guest simulation thread accesses
// these snapshots; native relationships, target selection and AI tasks stay intact.
struct CrowdMotion {Point position{}; double time{}; bool sampled=false;};
struct CrowdDancer {uint32_t actor{}; Point position{}; bool moving=false;};
struct ClubRecognition {
  pdz_nightclub::Identification identification;
  uint32_t target{};
  double evaluated=-1.,probed=-1.;
  float health=-1.f;
  bool hold=true,visible=false,blocked=false;
  unsigned moving=0;
};
std::map<uint32_t,CrowdMotion> crowd_motion;
std::vector<CrowdDancer> combat_dancers;
std::map<uint32_t,ClubRecognition> club_recognition;
double crowd_sampled=-1.,combat_updated=-1.;

void CombatReset() {
  crowd_motion.clear();combat_dancers.clear();club_recognition.clear();
  crowd_sampled=combat_updated=-1.;
}
void CombatForget(uint32_t actor) {
  crowd_motion.erase(actor);club_recognition.erase(actor);
  std::erase_if(combat_dancers,[&](const auto& dancer){return dancer.actor==actor;});
}
double CombatTime(uint8_t* base) {
  return std::bit_cast<float>(REX_LOAD_U32(0x82E2F334));
}
bool CombatHealth(PPCContext call,uint8_t* base,uint32_t actor,float& hp) {
  if(!Readable(actor,4)||call.r1.u32<2048)return false;
  const auto table=REX_LOAD_U32(actor);
  if(!Readable(table,336))return false;
  const auto fn=REX_LOAD_U32(table+332);
  if(fn<0x82100000||fn>=0x82D00000)return false;
  call.r1.u32-=2048;if(!Readable(call.r1.u32,2048))return false;
  call.r3.u64=actor;call.r4.u64=0;
  {auto ctx=call;REX_CALL_INDIRECT_FUNC(fn);call=ctx;}
  hp=float(call.f1.f64);return std::isfinite(hp)&&hp>0.f;
}
bool CombatInterior(uint8_t* base,uint32_t actor,uint32_t player) {
  if(LeaveMember(actor)||!Readable(actor,13040)||!Readable(player,60)||
     !InsideClub(Read(base,actor+48))||!InsideClub(Read(base,player+48)))return false;
  // An exterior guard wandering indoors keeps its authored encounter rules.
  for(const auto& a:actors)if(a.address==actor)
    return Readable(a.setup,268)&&InsideClub(Read(base,a.setup+4));
  return false;
}
bool CombatHead(PPCContext call,uint8_t* base,uint32_t actor,Point& point) {
  if(!Readable(actor,76))return false;
  const auto model=REX_LOAD_U32(actor+72);
  if(!Readable(model,80))return false;
  const auto definition=REX_LOAD_U32(model);
  if(!Readable(definition,16))return false;
  const auto skeleton=REX_LOAD_U32(definition+12);
  if(!Readable(skeleton,56))return false;
  const auto count=REX_LOAD_U32(skeleton+48),frame=REX_LOAD_U32(0x82FBE3C0);
  if(count<=17||count>256||frame>3||!REX_LOAD_U32(model+60)||
     !Readable(REX_LOAD_U32(skeleton+52),count*36)||
     !Readable(REX_LOAD_U32(model+60+frame*4),count*64)||
     !Readable(REX_LOAD_U32(model+40+frame*4),64)||call.r1.u32<2048)return false;
  call.r1.u32-=2048;if(!Readable(call.r1.u32,2048))return false;
  call.r3.u64=model;call.r4.u64=17;call.r5.u64=call.r1.u32+256;call.r6.u64=call.r1.u32+320;
  sub_82413B18(call,base);point=Read(base,call.r1.u32+368);
  const auto centre=Read(base,actor+48);
  return Finite(point)&&std::hypot(point.x-centre.x,point.y-centre.y,point.z-centre.z)<300.f;
}
uint32_t CombatTarget(uint8_t* base,uint32_t actor) {
  const auto priority=REX_LOAD_U32(actor+12652);
  return priority?priority:REX_LOAD_U32(actor+12628);
}
void CombatSampleCrowd(PPCContext ctx,uint8_t* base,double now) {
  if(crowd_sampled>=0.&&now>=crowd_sampled&&now-crowd_sampled<.1)return;
  if(now<crowd_sampled||now-crowd_sampled>.5)crowd_motion.clear();
  crowd_sampled=now;combat_dancers.clear();
  for(const auto& a:actors) {
    if(!Readable(a.address,6256))continue;
    const auto body=REX_LOAD_U32(a.address+5280);
    if(body<79||body>82)continue;
    // Native danger detection (821CBA60) marks evacuating guests with bit 0x10.
    // Dance animation alone must never count as crowd confusion.
    if(!(REX_LOAD_U32(a.address+6252)&0x10)){crowd_motion.erase(a.address);continue;}
    const auto point=Read(base,a.address+48);float hp=0;
    if(!InsideClub(point)||!CombatHealth(ctx,base,a.address,hp)){
      crowd_motion.erase(a.address);continue;
    }
    auto& motion=crowd_motion[a.address];
    const auto dt=now-motion.time;
    const auto distance=std::hypot(point.x-motion.position.x,point.z-motion.position.z);
    const bool moving=motion.sampled&&dt>0.&&dt<=.5&&
      distance/dt>=30.&&distance/dt<1200.;
    motion={point,now,true};combat_dancers.push_back({a.address,point,moving});
  }
}
pdz_nightclub::CrowdSample CombatCrowd(Point guard,Point player,unsigned& moving) {
  pdz_nightclub::CrowdSample result{};moving=0;
  for(const auto& dancer:combat_dancers) {
    const auto sample=pdz_nightclub::PureCrowdSample(guard,player,dancer.position);
    result.near_line|=sample.near_line;result.blocks_line|=sample.blocks_line;
    if(sample.near_line&&dancer.moving)++moving;
  }
  return result;
}
bool CombatUpdateGuard(PPCContext ctx,uint8_t* base,uint32_t actor,uint32_t player,double now) {
  if(!CombatInterior(base,actor,player)||CombatTarget(base,actor)!=player){
    club_recognition.erase(actor);return false;
  }
  auto& state=club_recognition[actor];
  if(state.target!=player||now<state.evaluated||now-state.evaluated>.5)state={};
  state.target=player;
  // The animation event and projectile hooks share this decision. The regular
  // simulation tick also updates it between shots, including slow-fire weapons.
  if(state.evaluated>=0.&&now>=state.evaluated&&now-state.evaluated<.05)return state.hold;
  state.evaluated=now;
  float hp=0;
  if(!CombatHealth(ctx,base,actor,hp)){
    state.identification.Reset();state.hold=true;return true;
  }
  const bool attacked=state.health>=0.f&&hp<state.health;state.health=hp;
  const auto from=Read(base,actor+48),to=Read(base,player+48);
  state.blocked=CombatCrowd(from,to,state.moving).blocks_line;
  if(state.probed<0.||now<state.probed||now-state.probed>=.1) {
    // Actor+48 is the animated bounding-sphere centre, not the feet. The native
    // world/dynamic trace must not add the old guessed +120 cm eye offset.
    const auto sight=Trace(ctx,base,actor,from,to);
    state.visible=sight.valid&&(!sight.hit||sight.object==player);
    // Low cover can hide the torso while the native head remains exposed.
    // Use validated skeleton points rather than making cover an immunity zone.
    Point guardHead{},playerHead{};
    if(!state.visible&&CombatHead(ctx,base,actor,guardHead)&&CombatHead(ctx,base,player,playerHead)) {
      const auto headSight=Trace(ctx,base,actor,guardHead,playerHead);
      state.visible=headSight.valid&&(!headSight.hit||headSight.object==player);
    }
    state.probed=now;
  }
  state.hold=state.identification.Update(now,player,state.visible,state.moving,state.blocked,attacked);
  return state.hold;
}
void CombatReport(double now) {
  if(rex::cvar::GetFlagByName("dev_debug_runtime")!="true")return;
  static double next=-1.;if(now>=next-2.&&now<next)return;next=now+2.;
  std::ofstream out("nightclub-combat-diagnostic.txt",std::ios::trunc);
  out<<"simulation_time="<<now<<" panicked_dancers="<<combat_dancers.size()
     <<" moving_dancers="<<std::count_if(combat_dancers.begin(),combat_dancers.end(),[](const auto& d){return d.moving;})<<'\n';
  for(const auto& [actor,state]:club_recognition)
    out<<std::hex<<actor<<std::dec<<" hold="<<state.hold<<" visible="<<state.visible
       <<" blocked="<<state.blocked<<" moving_in_sight="<<state.moving<<'\n';
}
void CombatTick(PPCContext ctx,uint8_t* base) {
  if(!SocialMission(base)){CombatReset();return;}
  const auto session=REX_LOAD_U32(0x82D6BFD8),player=SocialPlayer(base);
  if(REX_LOAD_U8(session)||pdz_cutscene::Active())return;
  const double now=CombatTime(base);
  if(!std::isfinite(now)||!Readable(player,60)){CombatReset();return;}
  if(now<combat_updated||now-combat_updated>.5)CombatReset();
  if(combat_updated>=0.&&now-combat_updated<.05)return;
  combat_updated=now;
  CombatSampleCrowd(ctx,base,now);
  for(const auto& [actor,state]:suspicion) {
    if(state.exposure.Stage()!=pdz_nightclub::SuspicionStage::Hostile){club_recognition.erase(actor);continue;}
    CombatUpdateGuard(ctx,base,actor,player,now);
  }
  CombatReport(now);
}
bool CombatHold(PPCContext ctx,uint8_t* base,uint32_t actor) {
  if(pdz_cutscene::Active()){club_recognition.erase(actor);return false;}
  const auto player=SocialPlayer(base);
  if(!CombatInterior(base,actor,player)||CombatTarget(base,actor)!=player){club_recognition.erase(actor);return false;}
  const double now=CombatTime(base);
  if(!std::isfinite(now)){club_recognition.erase(actor);return true;}
  CombatSampleCrowd(ctx,base,now);
  return CombatUpdateGuard(ctx,base,actor,player,now);
}
