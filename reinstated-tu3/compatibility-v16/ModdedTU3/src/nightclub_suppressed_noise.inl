// Native bullet processing also queues a shooter-associated hearing event.
// Suppressed muzzle reports are masked by the music inside the nightclub;
// impacts, near misses, damage, witnessed weapons and the alarm remain native.
namespace pdz_population {
namespace {
bool QuietClubShot(uint8_t* base,uint32_t shooter,uint32_t weapon) {
  if(!SocialMission(base)||pdz_cutscene::Active()||!shooter||
     shooter!=SocialPlayer(base)||!Readable(shooter,4084)||
     !InsideClub(Read(base,shooter+48))||!Readable(weapon,1284))return false;
  if(REX_LOAD_U32(weapon+92)!=shooter||
     (REX_LOAD_U32(shooter+4076)!=weapon&&REX_LOAD_U32(shooter+4080)!=weapon))return false;
  const auto type=REX_LOAD_U32(weapon+8),fire=REX_LOAD_U32(weapon+1280);
  if(!Readable(type,4)||!(REX_LOAD_U32(type)&0x10)||!Readable(fire,84)||
     REX_LOAD_U32(fire+28)!=weapon)return false;
  // The native suppressor getters 8224F0E0/822594D0/8224C608 use these two
  // bytes together. Shot mode r8 selects an attack variant, not a silencer.
  return (REX_LOAD_U8(fire+83)&REX_LOAD_U8(fire+65))!=0;
}
struct ClubShot;
thread_local const ClubShot* active_club_shot=nullptr;
struct ClubShot {
  const ClubShot* previous;
  uint32_t shooter;
  bool quiet;
  ClubShot(uint8_t* base,uint32_t actor,uint32_t weapon)
    :previous(active_club_shot),shooter(actor),quiet(QuietClubShot(base,actor,weapon)) {
    active_club_shot=this;
  }
  ~ClubShot(){active_club_shot=previous;}
  ClubShot(const ClubShot&)=delete;
  ClubShot& operator=(const ClubShot&)=delete;
};
bool QuietMuzzleReport(const PPCContext& ctx) {
  // 8223FC00 calls 8226FFD8 at 822405DC after its weapon-noise-radius lookup.
  // The active StockTU3 unit16 object retains the LR store immediately before
  // this call. Do not filter other callers merely because Joanna holds a gun:
  // damage/explosions can queue their own noise during this same bullet scope.
  return active_club_shot&&active_club_shot->quiet&&
    active_club_shot->shooter==ctx.r4.u32&&uint32_t(ctx.lr)==0x822405E0;
}
}
}
REX_EXTERN(__imp__sub_8223FC00);
REX_HOOK_RAW(sub_8223FC00) {
  const pdz_population::ClubShot shot(base,ctx.r3.u32,ctx.r4.u32);
  // DK Mode unlock: her own shot at maximum zoom, judged when the trace
  // returns (dk_mode.cpp). Before the self-shot Arm changes the flags.
  const pdz_dk_mode::Shot dkShot(ctx,base);
  // First-person body: her own shot at her own legs may hit them (self_shot.cpp).
  const pdz_self_shot::Arm selfShot(ctx,base);
  __imp__sub_8223FC00(ctx,base);
}
REX_EXTERN(__imp__sub_8226FFD8);
REX_HOOK_RAW(sub_8226FFD8) {
  if(pdz_population::QuietMuzzleReport(ctx))return;
  __imp__sub_8226FFD8(ctx,base);
}
