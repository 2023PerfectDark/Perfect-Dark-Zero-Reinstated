#include "../src/headshots_only_policy.h"
using pdz_challenge::BlockBodyImpact;
static_assert(!BlockBodyImpact(true,true,true,true,1));
static_assert(!BlockBodyImpact(true,true,true,true,2));
static_assert(BlockBodyImpact(true,true,true,true,0));
static_assert(BlockBodyImpact(true,true,true,true,3));
static_assert(BlockBodyImpact(true,true,true,true,8));
static_assert(!BlockBodyImpact(false,true,true,true,3));
static_assert(!BlockBodyImpact(true,false,true,true,3));
static_assert(!BlockBodyImpact(true,true,false,true,3));
static_assert(!BlockBodyImpact(true,true,true,false,3));
int main() {}
