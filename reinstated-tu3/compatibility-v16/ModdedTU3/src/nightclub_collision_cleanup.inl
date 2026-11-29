// Include inside pdz_population's unnamed namespace after Actor/Trace/Readable.
// Declaration of pdz_population::Destroyed is provided by population.h.
bool RetireAddedActor(PPCContext call,uint8_t* base,uint32_t actor) {
  const auto found=std::find_if(actors.begin(),actors.end(),
    [&](const Actor& entry){return entry.address==actor;});
  if(found==actors.end()||!Readable(actor,13040))return false;
  const auto table=REX_LOAD_U32(actor);
  if(!Readable(table,4))return false;
  const bool owned=std::find(allocations.begin(),allocations.end(),found->setup)!=allocations.end();
  if(!CanRetireAddedActor(found->clone,owned,found->setup,REX_LOAD_U32(actor+84),
                         REX_LOAD_U32(actor+12),REX_LOAD_U32(table)))return false;
  // Native8251E618 marks entity flag0x8000. Native8251B978 checks that flag,
  // skips the actor's update and invokes its deleting virtual destructor with
  // r4=1 at8251BC4C on the next entity pass. It unlinks physics, AI and lists and
  // returns the character to its native pool. Never call/free the destructor
  // directly while custom collections may still hold iterators to this actor.
  call.r3.u64=actor;
  sub_8251E618(call,base);
  if(!(REX_LOAD_U32(actor+64)&0x8000u))return false;
  // Remove only mod-side references now; native destruction will harmlessly
  // call Destroyed again. Keep the cloned setup allocated until LevelEnded,
  // and do not refund the source's consumed spawn quota.
  pdz_population::Destroyed(actor);
  return true;
}
