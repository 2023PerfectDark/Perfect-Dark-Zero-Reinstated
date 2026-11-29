#pragma once
#include "npc_placement_policy.h"
#include <algorithm>
#include <vector>
#include <limits>
namespace pdz_dance {
using pdz_population::Point;
inline float Cross(Point a,Point b,Point c){return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);}
// The sunken floor's original dancer positions define a connected region.
// Raised perimeter spectators must not expand the dance floor into the club.
inline std::vector<Point> FloorAnchors(std::span<const Point> anchors){
 float low=std::numeric_limits<float>::infinity();
 for(auto p:anchors)if(pdz_population::Finite(p))low=std::min(low,p.y);
 std::vector<Point> out;
 for(auto p:anchors)if(pdz_population::Finite(p)&&p.y<=low+25.f)out.push_back(p);
 return out;
}
inline bool OnDanceFloor(Point player,std::span<const Point> anchors){
 if(!pdz_population::Finite(player))return false;
 auto points=FloorAnchors(anchors);if(points.size()<3)return false;
 float low=points[0].y,high=low;for(auto p:points){low=std::min(low,p.y);high=std::max(high,p.y);}
 // Actor origin is above the floor. Exclude the raised perimeter and upstairs.
 if(player.y<low-20.f||player.y>high+100.f)return false;
 std::sort(points.begin(),points.end(),[](Point a,Point b){return a.x<b.x||(a.x==b.x&&a.z<b.z);});
 points.erase(std::unique(points.begin(),points.end(),[](Point a,Point b){return a.x==b.x&&a.z==b.z;}),points.end());
 if(points.size()<3)return false;
 std::vector<Point> hull;
 for(auto p:points){while(hull.size()>=2&&Cross(hull[hull.size()-2],hull.back(),p)<=0)hull.pop_back();hull.push_back(p);}
 auto lower=hull.size();
 for(size_t i=points.size()-1;i-->0;){auto p=points[i];while(hull.size()>lower&&Cross(hull[hull.size()-2],hull.back(),p)<=0)hull.pop_back();hull.push_back(p);}
 if(hull.size()<4)return false;hull.pop_back();
 bool inside=true;float nearest=std::numeric_limits<float>::infinity();
 for(size_t i=0;i<hull.size();++i){
  auto a=hull[i],b=hull[(i+1)%hull.size()];if(Cross(a,b,player)<0)inside=false;
  float dx=b.x-a.x,dz=b.z-a.z,len=dx*dx+dz*dz;
  float t=len>0?std::clamp(((player.x-a.x)*dx+(player.z-a.z)*dz)/len,0.f,1.f):0;
  nearest=std::min(nearest,std::hypot(player.x-a.x-t*dx,player.z-a.z-t*dz));
 }
 // Include the empty edge beside the authored dancers, confirmed live by the player.
 return inside||nearest<=400.f;
}
}
