#pragma once
#include <cstdint>

namespace pdz_model_sync {
template<class Read32, class Read16, class Read8, class Access>
bool MaterialReady(uint32_t definition,uint32_t source,uint32_t destination,
                   Read32 u32,Read16 u16,Read8 u8,Access access) {
  if(!access(definition,108,false)||!access(source,20,false)||
     !access(destination,20,false))return false;
  auto buffer=[&](uint32_t offset,uint32_t bytes){
    return !bytes||(access(u32(source+offset),bytes,false)&&
                    access(u32(destination+offset),bytes,true));
  };
  const uint32_t matrices=u8(definition+21),vectors=u16(definition+22);
  if(!buffer(0,matrices*64)||!buffer(4,matrices)||
     !buffer(8,vectors*20)||!buffer(12,u8(definition+20)))return false;
  // Native code copies the optional effect only when the source has one.
  if(u32(source+16)&&(!buffer(16,72)||!access(u32(definition+104),65,false)))return false;
  return true;
}
// 82714220 dereferences two levels of node tables BEFORE MaterialReady runs.
// Validate exactly the entries the native loop will visit (40-byte definition
// records, 48-byte instance records). Null optional materials are legitimate.
template<class Read, class Access>
bool NodeTablesReady(uint32_t node,uint32_t source,uint32_t destination,
                     Read read,Access access) {
  if(!access(node,52,false))return false;
  const auto arrays=read(node+48),offset=read(node+12);
  const uint64_t src=uint64_t(source)+offset,dst=uint64_t(destination)+offset;
  if(src>UINT32_MAX-8||dst>UINT32_MAX-8||
     !access(uint32_t(src),8,false)||!access(uint32_t(dst),8,true)||
     !access(arrays,12,false))return false;
  const int32_t count=int32_t(read(arrays));
  if(count<=0)return true;
  if(uint32_t(count)>UINT32_MAX/48)return false;
  for(unsigned side=0;side<2;++side) {
    const auto definitions=read(arrays+4+side*4);
    if(!definitions)continue;
    if(!access(definitions,uint32_t(count)*40,false))return false;
    for(unsigned i=0;i<unsigned(count);++i) {
      if(!read(definitions+i*40))continue;
      const auto sourceTable=read(uint32_t(src)+4);
      if(!access(sourceTable,8,false))return false;
      const auto sourceEntries=read(sourceTable+side*4);
      if(!access(sourceEntries,uint32_t(count)*48,false))return false;
      if(!read(sourceEntries+i*48))continue;
      const auto destinationTable=read(uint32_t(dst)+4);
      if(!access(destinationTable,8,false)||
         !access(read(destinationTable+side*4),uint32_t(count)*48,false))return false;
    }
  }
  return true;
}
// Preflight every direct buffer copy in 8270B238 before its first write.
// The native routine continues past a zero-sized primary block, so optional
// secondary blocks must still be checked. Node/material callbacks retain their
// own format-specific validation.
template<class Read, class Access>
bool Ready(uint32_t definition, uint32_t source, uint32_t destination,
           Read read, Access access) {
  auto range=[&](uint32_t address,uint64_t bytes,bool write) {
    return !bytes || (address && bytes<=UINT32_MAX &&
        uint64_t(address)+bytes<=0x100000000ull &&
        access(address,uint32_t(bytes),write));
  };
  // The last unconditional descriptor read is +80; native frame pointers
  // extend through +24 even when the primary block at +4 is absent.
  if (!range(definition,84,false)||!range(source,28,false)||
      !range(destination,28,false)) return false;
  auto copy=[&](uint32_t srcOffset,uint32_t dstOffset,uint64_t bytes) {
    return !bytes || (range(read(source+srcOffset),bytes,false) &&
                     range(read(destination+dstOffset),bytes,true));
  };
  if (!copy(4,4,uint64_t(read(definition+32))*4)) return false;
  const uint64_t nodes=uint64_t(read(definition+40))*4;
  if (nodes && !range(read(definition+36),nodes,false)) return false;
  const auto secondaryBytes=read(definition+52);
  // Both destinations deliberately use source+12. Source+16 is not copied.
  if (!copy(12,12,secondaryBytes)||!copy(12,16,secondaryBytes)||
      !copy(20,20,read(definition+80))) return false;
  const auto entries=read(definition+48);
  if (entries && (!range(entries,4,false)||
                  !copy(24,24,uint64_t(read(entries))*20))) return false;
  return true;
}
}
