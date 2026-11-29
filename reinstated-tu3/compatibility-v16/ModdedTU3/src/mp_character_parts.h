#pragma once
#include "mp_characters.h"
#include <algorithm>

namespace pdz_mp {
// A head-only override must retain the native body even when that body has no
// entry in the additional-character catalog. Native definition/resource checks
// still decide whether the resulting combination can actually be loaded.
inline bool CombineParts(const std::vector<Character>& catalog, unsigned bodyChoice,
                         unsigned headChoice, unsigned nativeBody,
                         bool independent, unsigned nativeHead, Character& result) {
 if((!bodyChoice&&!headChoice)||bodyChoice>catalog.size()||headChoice>catalog.size())return false;
 if(bodyChoice)result=catalog[bodyChoice-1];
 else {
  if(nativeBody==0xffffffffu)return false;
  const auto native=std::find_if(catalog.begin(),catalog.end(),
                               [&](const auto& item){return item.body==nativeBody;});
  result=native!=catalog.end()?*native:Character{u"Native body",nativeBody,nativeHead,nativeBody};
 }
 if(headChoice)result.head=catalog[headChoice-1].head;
 else if(independent)result.head=nativeHead;
 return true;
}
}
