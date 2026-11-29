// Runs the actual generated 8270B238 against checked guest memory. Adjacent
// node/animation callbacks are stubs; its direct copies execute unchanged.
#include "../src/model_sync_check.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

union PPCRegister { uint64_t u64{}; int64_t s64; uint32_t u32; int32_t s32; };
struct Compare {
  bool lt{},eq{},gt{};
  template<class T> void compare(T a,T b,int) {lt=a<b;eq=a==b;gt=a>b;}
};
struct PPCContext {
  PPCRegister r1,r3,r4,r5,r9,r10,r11,r12,r27,r28,r29,r30,r31;
  uint64_t lr{};int xer{};Compare cr6,cr0;
};
struct Region {uint32_t address,bytes;bool writable;};
std::array<uint8_t,0x10000> memory{};
std::vector<Region> regions;
unsigned writes=0,copies=0,nodeCalls=0,animationCalls=0;
bool access(uint32_t p,uint32_t n,bool write) {
  if(!p||uint64_t(p)+n>memory.size())return false;
  for(const auto& r:regions)
    if(p>=r.address&&uint64_t(p)+n<=uint64_t(r.address)+r.bytes&&(!write||r.writable))return true;
  return false;
}
uint32_t read(uint32_t p) {
  if(!access(p,4,false))throw std::runtime_error("unvalidated guest read");
  uint32_t value=0;for(unsigned i=0;i<4;++i)value=(value<<8)|memory[p+i];return value;
}
void write(uint32_t p,uint32_t value) {
  if(!access(p,4,true))throw std::runtime_error("invalid guest write");
  for(unsigned i=0;i<4;++i)memory[p+3-i]=uint8_t(value>>(i*8));
  ++writes;
}
#define REX_FUNC_PROLOGUE()
#define REX_LOAD_U32(a) read(a)
#define REX_STORE_U32(a,v) write(a,v)
#define DEFINE_REX_FUNC(name) void name(PPCContext& ctx,uint8_t* base)
void __savegprlr_27(PPCContext&,uint8_t*){}
void __restgprlr_27(PPCContext&,uint8_t*){}
void sub_8270B1C8(PPCContext&,uint8_t*){++nodeCalls;}
void sub_8270BDB8(PPCContext&,uint8_t*){++animationCalls;}
void sub_82AA8CC0(PPCContext& c,uint8_t*) {
  const auto count=c.r5.u32;
  if(!count)return;
  if(!access(c.r3.u32,count,true)||!access(c.r4.u32,count,false))
    throw std::runtime_error("invalid native memcpy");
  for(unsigned i=0;i<count;++i)memory[c.r3.u32+i]=memory[c.r4.u32+i];
  ++copies;++writes;
}
#include "native_model_sync.inc"

constexpr uint32_t definition=0x100,source=0x200,destination=0x300;
void fixture() {
  memory.fill(0);regions={{definition,84,true},{source,28,true},{destination,28,true},
    {0x400,4,true},{0x500,4,true},{0x600,4,true},{0x700,32,true},{0x800,32,true},
    {0x900,16,true},{0xa00,16,true},{0xb00,16,true},{0xc00,24,true},{0xd00,24,true},
    {0xe00,40,true},{0xf00,40,true},{0xe000,0x1000,true}};
  write(definition+32,8);write(source+4,0x700);write(destination+4,0x800);
  write(definition+36,0x500);write(definition+40,1);write(0x500,0x600);
  write(definition+52,16);write(source+12,0x900);write(destination+12,0xa00);write(destination+16,0xb00);
  write(definition+80,24);write(source+20,0xc00);write(destination+20,0xd00);
  write(definition+48,0x400);write(0x400,2);write(source+24,0xe00);write(destination+24,0xf00);
  for(const auto& r:regions)if(r.address>=0x700&&r.address<0x1000)
    for(unsigned i=0;i<r.bytes;++i)memory[r.address+i]=uint8_t(i+r.address/0x100);
  writes=copies=nodeCalls=animationCalls=0;
}
bool ready() {return pdz_model_sync::Ready(definition,source,destination,read,access);}
void native() {
  PPCContext c;c.r1.u32=0xef00;c.r3.u32=definition;c.r4.u32=source;c.r5.u32=destination;
  sub_8270B238(c,nullptr);assert(c.r1.u32==0xef00);
}
void guarded() {if(ready())native();}
void same(uint32_t a,uint32_t b,unsigned bytes) {
  for(unsigned i=0;i<bytes;++i)assert(memory[a+i]==memory[b+i]);
}
int main() {
  fixture();assert(ready());native();assert(copies==5&&nodeCalls==1);
  same(0x700,0x800,32);same(0x900,0xa00,16);same(0x900,0xb00,16);
  same(0xc00,0xd00,24);same(0xe00,0xf00,40);
  // Source+16 is intentionally absent: both secondary destinations come from +12.
  assert(read(source+16)==0);
  for(const auto pointer:{source+4,destination+4,source+12,destination+12,
      destination+16,source+20,destination+20,source+24,destination+24}) {
    fixture();write(pointer,0);writes=0;
    assert(!ready());guarded();assert(writes==0);
    // The original native routine really faults if allowed to reach this copy.
    bool fault=false;try{native();}catch(const std::runtime_error&){fault=true;}
    assert(fault);
  }
  // A zero primary count must not bypass validation of a later secondary copy.
  fixture();write(definition+32,0);write(source+4,0);write(destination+4,0);
  assert(ready());write(destination+16,0);writes=0;assert(!ready());guarded();assert(writes==0);
  // Zero counts and absent optional descriptors permit absent buffer pointers.
  fixture();write(definition+32,0);write(definition+40,0);write(definition+48,0);
  write(definition+52,0);write(definition+80,0);
  for(unsigned i=0;i<28;i+=4){write(source+i,0);write(destination+i,0);}
  assert(ready());native();assert(copies==0&&nodeCalls==0);
  // A present zero-entry descriptor does not need its per-frame arrays either.
  write(definition+48,0x400);write(0x400,0);assert(ready());native();assert(copies==0);
  // Short headers, node arrays, optional count descriptors and destinations
  // are rejected before any generated function writes to memory.
  for(const auto address:{definition,source,destination,0x400u,0x500u,0xa00u,0xb00u,0xd00u,0xf00u}) {
    fixture();for(auto& r:regions)if(r.address==address)--r.bytes;
    writes=0;assert(!ready());guarded();assert(writes==0);
  }
  fixture();for(auto& r:regions)if(r.address==0xb00)r.writable=false;
  assert(!ready());
  for(const auto count:{definition+32,definition+40,0x400u}) {
    fixture();write(count,UINT32_MAX);assert(!ready());
  }
  fixture();write(source+12,UINT32_MAX-7);assert(!ready());
  fixture();write(destination+16,UINT32_MAX-7);assert(!ready());
  // A permissive access backend must not allow overflow or wrapping on its own.
  auto all=[](uint32_t,uint32_t,bool){return true;};
  assert(!pdz_model_sync::Ready(UINT32_MAX-4,source,destination,read,all));
  fixture();write(definition+32,UINT32_MAX);
  assert(!pdz_model_sync::Ready(definition,source,destination,read,all));
  std::cout<<"PASS: native model sync direct-copy regions, optional nulls, zero-primary secondary checks, truncation, write access and overflow\n";
}
