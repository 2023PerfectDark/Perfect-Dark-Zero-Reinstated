#pragma once
#include <rex/ui/overlay/achievement_notification.h>
#include <rex/system/achievement_manager.h>
#include "utils.h"
#include "cheat_unlock_audio.h"
#include "nightclub_dance.h"
#include "self_shot.h"
#include "dk_mode.h"
#include "achievement_animation.h"
#include "achievement_resources.h"
#include "cutscene_subtitles.h"
#include <Windows.h>
#include <span>
#include <deque>
#include <set>
#include <mutex>
#include <chrono>
#include <cmath>
#include <fstream>
#include <cctype>
#include <rex/ui/immediate_drawer.h>
#include <rex/ui/image_decode.h>

// Shared queue outlives any in-flight guest callback during shutdown.
class PdzAchievementPopup final : public rex::ui::AchievementNotificationDialog {
 struct Pending { rex::system::AchievementEvent event; };
 struct State {
  std::mutex mutex;
  std::deque<Pending> queue;
  std::set<std::pair<uint32_t,uint64_t>> seen;
  void Push(const rex::system::AchievementEvent& event) {
   std::lock_guard lock(mutex);
   if(seen.emplace(event.achievement.id,event.unlocked_at_filetime).second)queue.push_back({event});
  }
 };
 std::shared_ptr<State> state_=std::make_shared<State>();
 rex::system::AchievementManager& manager_;
 uint64_t listener_=0;
 std::chrono::steady_clock::time_point started_{};
 bool showing_=false;
 bool rare_=false;
 rex::ui::ImmediateDrawer* renderer_;
 std::unique_ptr<rex::ui::ImmediateTexture> xbox_,trophy_,trophyBase_,diamond_,gamerscore_;
 bool art_loaded_=false;
 SDL_AudioStream* audio_=nullptr;
 bool audio_initialized_=false;
 static std::span<const uint8_t> Resource(int id) {
  const auto module=GetModuleHandleW(nullptr);
  const auto resource=FindResourceW(module,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
  if(!resource)return {};
  const auto loaded=LoadResource(module,resource);
  const auto size=SizeofResource(module,resource);
  const auto* data=static_cast<const uint8_t*>(LockResource(loaded));
  return data?std::span<const uint8_t>(data,size):std::span<const uint8_t>{};
 }
 std::unique_ptr<rex::ui::ImmediateTexture> LoadArt(int id) {
  const auto encoded=Resource(id);
  if(encoded.empty()){REXLOG_ERROR("Embedded achievement image {} is missing",id);return {};}
  int width=0,height=0;
  auto pixels=rex::ui::DecodeImageRGBA(encoded.data(),encoded.size(),width,height);
  if(pixels.empty()||width<=0||height<=0||width>4096||height>4096) {
   REXLOG_ERROR("Embedded achievement image {} could not be decoded",id);return {};
  }
  return renderer_->CreateTexture(width,height,rex::ui::ImmediateTextureFilter::kLinear,false,pixels.data());
 }
 bool PlaySound() {
  if(!audio_initialized_)audio_initialized_=SDL_InitSubSystem(SDL_INIT_AUDIO);
  if(!audio_initialized_)return false;
  if(audio_){SDL_DestroyAudioStream(audio_);audio_=nullptr;}
  const auto wave=Resource(rare_?PDZ_ACHIEVEMENT_RARE_AUDIO:PDZ_ACHIEVEMENT_REGULAR_AUDIO);
  if(wave.empty())return false;
  auto* input=SDL_IOFromConstMem(wave.data(),wave.size());
  if(!input)return false;
  SDL_AudioSpec spec{};Uint8* samples=nullptr;Uint32 size=0;
  if(!SDL_LoadWAV_IO(input,true,&spec,&samples,&size))return false;
  audio_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
  const bool played=audio_&&SDL_PutAudioStreamData(audio_,samples,int(size))&&
      SDL_FlushAudioStream(audio_)&&SDL_ResumeAudioStreamDevice(audio_);
  SDL_free(samples);
  if(!played&&audio_){SDL_DestroyAudioStream(audio_);audio_=nullptr;}
  return played;
 }
 std::chrono::steady_clock::time_point replay_checked_{};
 public:
 PdzAchievementPopup(rex::ui::ImGuiDrawer* drawer,rex::system::AchievementManager& manager,rex::ui::ImmediateDrawer* renderer)
  :AchievementNotificationDialog(drawer),manager_(manager),renderer_(renderer) {
  std::weak_ptr<State> weak=state_;
  listener_=manager_.RegisterUnlockCallback([weak](const auto& event){if(auto state=weak.lock())state->Push(event);});
 }
 ~PdzAchievementPopup() override {
  manager_.UnregisterCallback(listener_);
  if(audio_)SDL_DestroyAudioStream(audio_);
  if(audio_initialized_)SDL_QuitSubSystem(SDL_INIT_AUDIO);
 }
 void Push(const rex::system::AchievementEvent& event) override {state_->Push(event);}
 private:
 void OnDraw(ImGuiIO&) override {
  rex::system::AchievementEvent event;
  const auto now=std::chrono::steady_clock::now();
  // One-shot local preview request: replay presentation without unlocking anything.
  if(now-replay_checked_>=std::chrono::seconds(1)) {
   replay_checked_=now;
   // Explicit, one-shot local unlock requested by the player.
   const auto unlockRequest=utils::SettingsDir()/"achievement-unlock-name.txt";
   std::ifstream unlockInput(unlockRequest);
   std::string requested;
   if(unlockInput&&std::getline(unlockInput,requested)) {
    unlockInput.close();
    auto normalize=[](const std::string& value){std::string result;for(unsigned char c:value)if(std::isalnum(c))result+=char(std::tolower(c));return result;};
    const auto wanted=normalize(requested);
    for(const auto& info:manager_.ListAchievements()) {
     if(!wanted.empty()&&normalize(info.label)==wanted) {
      std::error_code error;
      if(std::filesystem::remove(unlockRequest,error)) {
       const auto result=manager_.UnlockAchievement(info.id,rex::system::AchievementNotification::kShow);
       if(result==rex::system::AchievementUnlockResult::kAlreadyUnlocked) {
        std::lock_guard lock(state_->mutex);
        state_->queue.push_back({{info,manager_.GetUnlockTime(info.id)}});
       }
       REXLOG_INFO("Requested achievement unlocked: {} ({} G)",info.label,info.gamerscore);
      }
      break;
     }
    }
   }
   const auto request=utils::SettingsDir()/"achievement-replay.txt";
   std::ifstream input(request);
   if(input) {
    std::vector<rex::system::AchievementEvent> replay;
    uint32_t id;
    while(input>>id) {
     if(manager_.IsUnlocked(id))
      if(auto info=manager_.FindAchievement(id))replay.push_back({*info,manager_.GetUnlockTime(id)});
    }
    input.close();
    std::error_code error;
    if(std::filesystem::remove(request,error)) {
     std::lock_guard lock(state_->mutex);
     for(const auto& item:replay)state_->queue.push_back({item});
    }
   }
  }
  float age=0;
  {
   std::lock_guard lock(state_->mutex);
   if(showing_) {
    age=std::chrono::duration<float>(now-started_).count();
    if(age>=pdz_achievement::CycleSeconds){state_->queue.pop_front();showing_=false;}
   }
   if(state_->queue.empty())return;
   if(!showing_) {
    started_=now;age=0;showing_=true;
    // Offline rarity policy; explicit IDs may be supplied in settings.
    rare_=state_->queue.front().event.achievement.gamerscore>=25;
    std::ifstream rarity(utils::SettingsDir()/"achievement-rare-ids.txt");
    uint32_t rareId;
    while(rarity>>rareId)if(rareId==state_->queue.front().event.achievement.id)rare_=true;
    if(!PlaySound()) {
     REXLOG_WARN("Embedded achievement sound failed: {}; using unlock sound",SDL_GetError());
     pdz_cheats::unlock_audio.Play();
    }
   }
   event=state_->queue.front().event;
  }
  if(!art_loaded_) {
   art_loaded_=true;
   xbox_=LoadArt(PDZ_ACHIEVEMENT_XBOX);trophy_=LoadArt(PDZ_ACHIEVEMENT_TROPHY);
   trophyBase_=LoadArt(PDZ_ACHIEVEMENT_TROPHY_BASE);
   diamond_=LoadArt(PDZ_ACHIEVEMENT_RARE_ATLAS);gamerscore_=LoadArt(PDZ_ACHIEVEMENT_GAMERSCORE);
  }
  if(age>=pdz_achievement::AnimationSeconds)return;
  const auto frame=pdz_achievement::Sample(age);
  const auto* vp=ImGui::GetMainViewport();
  const float scale=std::min(vp->Size.y/720.f,vp->Size.x/380.f);
  const float h=75*scale,w=frame.width*scale;
  const float center=vp->Pos.x+vp->Size.x*.5f;
  const float x=center-w*.5f,y=vp->Pos.y+vp->Size.y-100*scale;
  auto* d=ImGui::GetForegroundDrawList();
  // Reuse Segoe UI prepared during font setup; never mutate a locked atlas.
  auto* font=pdz_subtitles::Font();
  if(!font)font=ImGui::GetFont();
  auto alpha=[](float value){return int(std::clamp(value,0.f,1.f)*255.f+.5f);};
  d->AddRectFilled({x,y},{x+w,y+h},IM_COL32(57,150,12,alpha(frame.bannerAlpha)),h/2);
  if(frame.textAlpha>0&&frame.bannerAlpha>0) {
   const float slide=frame.textY;
   d->PushClipRect({x+80*scale,y},{x+w-12*scale,y+h},true);
   auto text=[&](const std::string& value,float py,float size){
    float extent=font->CalcTextSizeA(size*scale,10000,0,value.c_str()).x;
    float sizePx=size*scale*std::min(1.f,248*scale/std::max(1.f,extent));
    d->AddText(font,sizePx,{x+95*scale,y+(py+slide)*scale},IM_COL32(255,255,255,alpha(frame.textAlpha)),value.c_str());
   };
   // Cheat-unlock achievements (dance floor, self-shot, DK Mode) show no gamerscore.
   const bool danceReward=event.achievement.id==pdz_dance::Achievement||
                          event.achievement.id==pdz_self_shot::Achievement||
                          event.achievement.id==pdz_dk_mode::Achievement;
   text(rare_?"Rare achievement unlocked":"Achievement unlocked",18,16);
   if(!danceReward&&gamerscore_)d->AddImage(reinterpret_cast<ImTextureID>(gamerscore_.get()),
    {x+95*scale,y+(40+slide)*scale},{x+115*scale,y+(60+slide)*scale},{0,0},{1,1},
    IM_COL32(255,255,255,alpha(frame.textAlpha)));
   const std::string detail=danceReward?event.achievement.label:std::to_string(event.achievement.gamerscore)+" - "+event.achievement.label;
   const float extent=font->CalcTextSizeA(17*scale,10000,0,detail.c_str()).x;
   const float sizePx=17*scale*std::min(1.f,(danceReward?248:223)*scale/std::max(1.f,extent));
   d->AddText(font,sizePx,{x+(danceReward?95:120)*scale,y+(42+slide)*scale},
    IM_COL32(255,255,255,alpha(frame.textAlpha)),detail.c_str());
   d->PopClipRect();
  }
  // The circle is a separate layer above the expanding banner. Its pulse
  // rings, bounce and icon fades follow the original independent keyframes.
  const ImVec2 c{center+frame.circleX*scale,y+h*.5f};
  const float radius=h*.5f*frame.circleScale;
  const int red=int(57+9*frame.circleColor),green=int(150+24*frame.circleColor),blue=int(12+2*frame.circleColor);
  d->AddCircleFilled(c,radius,IM_COL32(red,green,blue,alpha(frame.circleAlpha)),64);
  d->AddCircleFilled(c,radius*frame.pulseScale,IM_COL32(64,169,14,alpha(frame.circleAlpha*frame.pulseAlpha)),64);
  d->AddCircleFilled(c,radius*frame.delayedPulseScale,IM_COL32(50,131,10,alpha(frame.circleAlpha*frame.delayedPulseAlpha)),64);
  auto icon=[&](rex::ui::ImmediateTexture* texture,float width,float height,float opacity=1.f){
   if(texture&&opacity>0) {
    const float iw=std::abs(width)*scale*frame.circleScale,ih=height*scale*frame.circleScale;
    d->AddImage(reinterpret_cast<ImTextureID>(texture),
     {c.x-iw*.5f,c.y-ih*.5f},{c.x+iw*.5f,c.y+ih*.5f},
     {width<0?1.f:0.f,0},{width<0?0.f:1.f,1},IM_COL32(255,255,255,alpha(frame.circleAlpha*opacity)));
   }
  };
  if(rare_&&frame.rareAlpha>0&&diamond_) {
   // Atlas preserves all 147 original frames at 150x150 each (15 columns).
   const float u=(frame.rareFrame%15)/15.f,v=(frame.rareFrame/15)/10.f;
   d->AddImageRounded(reinterpret_cast<ImTextureID>(diamond_.get()),{c.x-radius,c.y-radius},{c.x+radius,c.y+radius},
    {u,v},{u+1.f/15,v+.1f},IM_COL32(255,255,255,alpha(frame.circleAlpha*frame.rareAlpha)),radius);
  }
  if(!rare_) {
   icon(trophyBase_.get(),37.5f,37.5f,frame.trophyAlpha);
   icon(trophy_.get(),37.5f*frame.trophyCos,37.5f,frame.trophyAlpha);
  }
  icon(xbox_.get(),37.5f,37.5f,frame.xboxAlpha);
 }
};
