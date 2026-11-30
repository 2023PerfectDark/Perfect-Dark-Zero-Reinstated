#include "mission_clock.h"
#include <bit>
#include <cmath>
#include "perfect_dark_zero_mode.h"
#include "pd_menu_state.h"
#include "mission_summary_state.h"
#include "cheat_progress.h"
#include "dance_reward_progress.h"
#include "self_shot_reward.h"
#include "dk_mode_reward.h"
#include "nightclub_dance.h"
#include "debug_position.h"
#include "weapon_challenge.h"
#include "mp_characters.h"
#include "update_service.h"
#include "generated/default/pdzstocktu3_init.h"
#include "campaign_menu.h"
#include "game_cvars.h"
#include "mousehook.h"
#include "surface_runtime.h"
#include "view_model.h"
#include "mp_progression_runtime.h"
#include "coop_ally.h"
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/ui/window.h>
#include <rex/ui/windowed_app_context.h>
#include <rex/system/xmemory.h>
#include <rex/system/kernel_state.h>
#include <array>
#include <atomic>
#include <string>
#include <map>
#include <chrono>
#include <algorithm>
#include <bit>
#include <cmath>

REX_EXTERN(__imp__sub_8279CA28);
REX_EXTERN(__imp__sub_8279C9A0);
REX_EXTERN(__imp__sub_82231CE0);
REX_EXTERN(__imp__sub_82231178);
namespace {
std::atomic<bool> choosing{false}, cancel{false};
uint32_t scene = 0, mission_control = 0;
std::array<uint32_t, 4> controls{};
std::array<std::u16string, 4> original_text;
struct HelpText { std::u16string original, displayed; };
std::map<uint32_t, HelpText> help_text;
std::map<uint32_t, HelpText> portrait_paths;
unsigned selected = 0;
bool busy = false;
// Set while the mission screens opened from GAME STYLE are showing. The scene
// keeps its style labels, so the game's own transitions fade them both ways.
bool style_away = false, style_left = false, style_released = false;
std::chrono::steady_clock::time_point style_left_at{};
// Fade of the scene and its picture panel around a change of their contents.
enum class StyleFade { None, Open, Close, In };
StyleFade style_fade = StyleFade::None;
std::chrono::steady_clock::time_point style_fade_start{};
uint32_t fade_scene = 0, info_panel = 0, fade_panel = 0;
constexpr float kStyleFadeSeconds = .13f;
uint32_t solo_handle=0, bot_coop_handle=0, local_coop_handle=0;
bool routing_bot_coop=false;


bool Valid(uint32_t p, uint32_t length) {
  auto* rt = rex::Runtime::instance();
  if (!rt || !p || uint64_t(p) + length > 0x100000000ull) return false;
  for (uint64_t a = p; a < uint64_t(p) + length;) {
    auto* heap = rt->memory()->LookupHeap(uint32_t(a));
    uint32_t protection = 0;
    if (!heap || !heap->QueryProtect(uint32_t(a), &protection) ||
        !(protection & rex::memory::kMemoryProtectRead)) return false;
    a = (a / heap->page_size() + 1) * heap->page_size();
  }
  return true;
}
std::u16string ReadText(uint32_t p, uint8_t* base) {
  std::u16string value;
  for (unsigned i = 0; i < 512 && Valid(p + i * 2, 2); ++i) {
    auto c = REX_LOAD_U16(p + i * 2);
    if (!c) break;
    value += char16_t(c);
  }
  return value;
}
void WriteText(uint32_t p, std::u16string_view text, uint8_t* base) {
  for (unsigned i = 0; i < text.size(); ++i) REX_STORE_U16(p + i * 2, text[i]);
  REX_STORE_U16(p + text.size() * 2, 0);
}
uint32_t Element(PPCContext& call, uint32_t handle, uint8_t* base) {
  call.r3.u64 = handle; call.r4.u64 = REX_LOAD_U32(0x82D363C4);
  sub_827897B0(call, base);
  return call.r3.u32;
}
uint32_t Child(PPCContext& call, uint32_t parent, std::u16string_view id, uint8_t* base) {
  const uint32_t out = call.r1.u32 + 80, text = call.r1.u32 + 128;
  WriteText(text, id, base); REX_STORE_U32(out, 0);
  call.r3.u64 = parent; call.r4.u64 = text; call.r5.u64 = out;
  sub_8278AB18(call, base);
  return REX_LOAD_U32(out);
}
std::u16string GetText(PPCContext& call, uint32_t handle, uint8_t* base,
                       uint32_t property = 0x82001184) {
  call.r3.u64 = handle; call.r4.u64 = property;
  sub_823B6D78(call, base);
  return ReadText(call.r3.u32, base);
}
void SetText(PPCContext& call, uint32_t handle, std::u16string_view text, uint8_t* base,
             uint32_t property = 0x82001184) {
  WriteText(call.r1.u32 + 256, text, base);
  call.r3.u64 = handle; call.r4.u64 = property; call.r5.u64 = call.r1.u32 + 256;
  sub_823B7160(call, base); // Native property setter owns/copies the UTF-16 string.
}
// The updater is a fourth native button beneath Options.
auto& updatePage=pdz_menu::page;
uint32_t updateEntry=0;
uint32_t exitEntry=0;
auto& updateBack=pdz_menu::back;
std::array<uint32_t,4> updateControls{};
std::array<std::u16string,4> updateOriginal{};
uint32_t originalOptionsControl=0;
std::vector<std::u16string> changelogPages;
size_t changelogPage=0;
void UpdateNavigation(PPCContext& call,uint8_t* base,uint32_t handle,unsigned offset,std::u16string_view target){
  call.r3.u64=handle;sub_8277BE58(call,base);handle=call.r3.u32;
  call.r3.u64=handle;call.r4.u64=REX_LOAD_U32(0x82D363F8);sub_827897B0(call,base);
  const auto control=call.r3.u32;if(!Valid(control,40))return;
  if(ReadText(REX_LOAD_U32(control+offset),base)==target)return;
  WriteText(call.r1.u32+256,target,base);
  // Use XUI's owning string assignment on the actual Control navigation slot.
  // The derived Options class does not resolve these named properties.
  call.r3.u64=control+offset;call.r4.u64=call.r1.u32+256;sub_8277C058(call,base);
}
#include "native_mp_menu.inl"
void EnsureUpdateEntry(PPCContext& call,uint8_t* base,uint32_t options){
  // Render callbacks supply the Element alias, which cannot look up derived
  // Control state. Resolve the complete object before reading its navigation.
  call.r3.u64=options;sub_8277BE58(call,base);options=call.r3.u32;
  const auto e=Element(call,options,base);if(!Valid(e,240))return;
  const auto parent=REX_LOAD_U32(e+40);if(!Valid(parent,44))return;
  const auto existing=Element(call,updateEntry,base);
  if(Valid(existing,240)&&REX_LOAD_U32(existing+40)==parent){
    UpdateNavigation(call,base,options,32,u"CheckForUpdates");return;
  }
  updateEntry=0;
  call.r3.u64=options;call.r4.u64=REX_LOAD_U32(0x82D363F8);sub_827897B0(call,base);
  const auto visual=Valid(call.r3.u32,12)?ReadText(REX_LOAD_U32(call.r3.u32+8),base):u"DarkButton";
  const auto out=call.r1.u32+80;REX_STORE_U32(out,0);
  call.r3.u64=0x820AB28C;call.r4.u64=out;sub_827865B8(call,base);
  if(call.r3.s32<0)return;
  const auto h=REX_LOAD_U32(out);if(!h)return;
  SetText(call,h,u"CheckForUpdates",base,0x820A9608);
  SetText(call,h,u"CHECK FOR UPDATES",base);
  
  call.r3.u64=REX_LOAD_U32(parent);call.r4.u64=h;sub_8278A3B8(call,base);
  if(call.r3.s32<0){call.r3.u64=h;sub_82786628(call,base);return;}
  call.r3.u64=call.r1.u32+96;call.r4.u64=41;sub_827999E8(call,base);
  call.r3.u64=h;call.r4.u64=call.r1.u32+96;sub_82786680(call,base);
  WriteText(call.r1.u32+256,visual.empty()?u"DarkButton":visual,base);
  call.r3.u64=h;call.r4.u64=REX_LOAD_U32(0x82D363F8);sub_8277BDB0(call,base);
  const auto controlObject=call.r3.u32;
  REX_STORE_U32(call.r1.u32+112,5);REX_STORE_U32(call.r1.u32+116,call.r1.u32+256);
  call.r3.u64=0;call.r4.u64=controlObject;call.r5.u64=call.r1.u32+112;sub_8279D520(call,base);
  call.r3.u64=h;call.f1.f64=std::bit_cast<float>(REX_LOAD_U32(e+12));
  call.f2.f64=std::bit_cast<float>(REX_LOAD_U32(e+16));sub_8278E350(call,base);
  const auto v=call.r1.u32+96;
  REX_STORE_U32(v,REX_LOAD_U32(e+44));
  REX_STORE_U32(v+4,std::bit_cast<uint32_t>(std::bit_cast<float>(REX_LOAD_U32(e+48))+72.f));
  REX_STORE_U32(v+8,REX_LOAD_U32(e+52));
  call.r3.u64=h;call.r4.u64=v;sub_8278A7E8(call,base);
  UpdateNavigation(call,base,h,28,u"Options");
  UpdateNavigation(call,base,h,32,u"MissionMode");
  UpdateNavigation(call,base,options,32,u"CheckForUpdates");
  updateEntry=h;
  REXLOG_INFO("PDZ updater main-menu button created, visual length {}",visual.size());
}
// The native pause scene stays alive while the shared settings panel is open.
uint32_t pauseExtendedEntry=0;
bool extendedFromPause=false;
uint32_t PauseMenuOwner(uint32_t element,uint8_t* base){
  for(unsigned depth=0;element&&depth<64&&Valid(element,44);++depth){
    const auto id=ReadText(REX_LOAD_U32(element+4),base);
    if(id.starts_with(u"aid_darkxui_ingame_")&&id.find(u"start")!=std::u16string::npos)return element;
    element=REX_LOAD_U32(element+40);
  }
  return 0;
}
void EnsurePauseExtendedEntry(PPCContext& call,uint8_t* base,uint32_t options){
  // Render callbacks supply the Element alias, which cannot look up derived
  // Control state. Resolve the complete object before reading its navigation.
  call.r3.u64=options;sub_8277BE58(call,base);options=call.r3.u32;
  const auto e=Element(call,options,base);if(!Valid(e,240))return;
  const auto parent=REX_LOAD_U32(e+40);if(!Valid(parent,44))return;
  const auto existing=Element(call,pauseExtendedEntry,base);
  if(Valid(existing,240)&&REX_LOAD_U32(existing+40)==parent){
    UpdateNavigation(call,base,options,32,u"PauseExtendedOptions");return;
  }
  pauseExtendedEntry=0;
  call.r3.u64=options;call.r4.u64=REX_LOAD_U32(0x82D363F8);sub_827897B0(call,base);
  const auto visual=Valid(call.r3.u32,12)?ReadText(REX_LOAD_U32(call.r3.u32+8),base):u"DarkButton";
  const auto out=call.r1.u32+80;REX_STORE_U32(out,0);
  call.r3.u64=0x820AB28C;call.r4.u64=out;sub_827865B8(call,base);
  if(call.r3.s32<0)return;
  const auto h=REX_LOAD_U32(out);if(!h)return;
  SetText(call,h,u"PauseExtendedOptions",base,0x820A9608);
  SetText(call,h,u"EXTENDED OPTIONS",base);
  
  call.r3.u64=REX_LOAD_U32(parent);call.r4.u64=h;sub_8278A3B8(call,base);
  if(call.r3.s32<0){call.r3.u64=h;sub_82786628(call,base);return;}
  call.r3.u64=call.r1.u32+96;call.r4.u64=41;sub_827999E8(call,base);
  call.r3.u64=h;call.r4.u64=call.r1.u32+96;sub_82786680(call,base);
  WriteText(call.r1.u32+256,visual.empty()?u"DarkButton":visual,base);
  call.r3.u64=h;call.r4.u64=REX_LOAD_U32(0x82D363F8);sub_8277BDB0(call,base);
  const auto controlObject=call.r3.u32;
  REX_STORE_U32(call.r1.u32+112,5);REX_STORE_U32(call.r1.u32+116,call.r1.u32+256);
  call.r3.u64=0;call.r4.u64=controlObject;call.r5.u64=call.r1.u32+112;sub_8279D520(call,base);
  call.r3.u64=h;call.f1.f64=std::bit_cast<float>(REX_LOAD_U32(e+12));
  call.f2.f64=std::bit_cast<float>(REX_LOAD_U32(e+16));sub_8278E350(call,base);
  const auto v=call.r1.u32+96;
  REX_STORE_U32(v,REX_LOAD_U32(e+44));
  REX_STORE_U32(v+4,std::bit_cast<uint32_t>(std::bit_cast<float>(REX_LOAD_U32(e+48))+55.6f));
  REX_STORE_U32(v+8,REX_LOAD_U32(e+52));
  call.r3.u64=h;call.r4.u64=v;sub_8278A7E8(call,base);
  UpdateNavigation(call,base,h,28,u"buttonAbandon");
  UpdateNavigation(call,base,h,32,u"buttonControls");
  UpdateNavigation(call,base,options,32,u"PauseExtendedOptions");
  const auto first=Child(call,REX_LOAD_U32(parent),u"buttonControls",base);
  if(first)UpdateNavigation(call,base,first,28,u"PauseExtendedOptions");
  pauseExtendedEntry=h;
  REXLOG_INFO("PDZ pause Extended Options button created, visual length {}",visual.size());
}
void EnsureExitEntry(PPCContext& call,uint8_t* base){
  const auto e=Element(call,updateEntry,base);if(!Valid(e,240))return;
  const auto parent=REX_LOAD_U32(e+40);if(!Valid(parent,4))return;
  const auto existing=Element(call,exitEntry,base);
  if(Valid(existing,240)&&REX_LOAD_U32(existing+40)==parent)return;
  exitEntry=0;
  const auto out=call.r1.u32+80;REX_STORE_U32(out,0);
  call.r3.u64=0x820AB28C;call.r4.u64=out;sub_827865B8(call,base);
  if(call.r3.s32<0)return;
  const auto h=REX_LOAD_U32(out);if(!h)return;
  SetText(call,h,u"ExitGame",base,0x820A9608);SetText(call,h,u"EXIT",base);
  call.r3.u64=REX_LOAD_U32(parent);call.r4.u64=h;sub_8278A3B8(call,base);
  if(call.r3.s32<0){call.r3.u64=h;sub_82786628(call,base);return;}
  call.r3.u64=call.r1.u32+96;call.r4.u64=41;sub_827999E8(call,base);
  call.r3.u64=h;call.r4.u64=call.r1.u32+96;sub_82786680(call,base);
  WriteText(call.r1.u32+256,u"DarkButton",base);
  call.r3.u64=h;call.r4.u64=REX_LOAD_U32(0x82D363F8);sub_8277BDB0(call,base);
  const auto control=call.r3.u32;
  REX_STORE_U32(call.r1.u32+112,5);REX_STORE_U32(call.r1.u32+116,call.r1.u32+256);
  call.r3.u64=0;call.r4.u64=control;call.r5.u64=call.r1.u32+112;sub_8279D520(call,base);
  call.r3.u64=h;call.f1.f64=75.f;call.f2.f64=28.f;sub_8278E350(call,base);
  const auto v=call.r1.u32+96;
  REX_STORE_U32(v,std::bit_cast<uint32_t>(std::bit_cast<float>(REX_LOAD_U32(e+44))-20.f));
  REX_STORE_U32(v+4,std::bit_cast<uint32_t>(std::bit_cast<float>(REX_LOAD_U32(e+48))+62.f));
  REX_STORE_U32(v+8,REX_LOAD_U32(e+52));
  call.r3.u64=h;call.r4.u64=v;sub_8278A7E8(call,base);
  UpdateNavigation(call,base,h,28,u"CheckForUpdates");
  UpdateNavigation(call,base,h,32,u"MissionMode");
  exitEntry=h;
}
void ShowUpdateEntry(PPCContext& call,uint8_t* base,bool show){
  if(!updateEntry)return;
  const auto element=Element(call,updateEntry,base);if(!Valid(element,44))return;
  const auto parent=REX_LOAD_U32(element+40);if(!Valid(parent,4))return;
  const auto parentHandle=REX_LOAD_U32(parent);
  call.r3.u64=updateEntry;call.r4.u64=show;sub_8278A318(call,base);
  call.r3.u64=updateEntry;call.r4.u64=show;sub_8279A958(call,base); // XUI visibility, not just enabled state.
  if(exitEntry&&Element(call,exitEntry,base)){
    call.r3.u64=exitEntry;call.r4.u64=show;sub_8278A318(call,base);
    call.r3.u64=exitEntry;call.r4.u64=show;sub_8279A958(call,base);
    UpdateNavigation(call,base,updateEntry,32,u"ExitGame");
  }
  const auto options=Child(call,parentHandle,u"Options",base);
  const auto missions=Child(call,parentHandle,u"MissionMode",base);
  if(options)UpdateNavigation(call,base,options,32,show?u"CheckForUpdates":u"MissionMode");
  // Close the loop in both directions, restoring the three-button loop when hidden.
  if(missions)UpdateNavigation(call,base,missions,28,show?(exitEntry?u"ExitGame":u"CheckForUpdates"):u"Options");
}
std::u16string UpdateText(std::string_view text){
  std::u16string out;for(unsigned char c:text)out+=c>=32&&c<127?char16_t(c):u' ';
  return out.substr(0,220);
}
void UpdateLabels(PPCContext& call,uint8_t* base){
  if(pdz_menu::Overlay())return;
  if(updatePage==1){
    UpdateNavigation(call,base,updateControls[0],28,u"combat arena");
    UpdateNavigation(call,base,updateControls[0],32,u"combat arena");
    UpdateNavigation(call,base,updateControls[1],28,u"MissionMode");
    UpdateNavigation(call,base,updateControls[1],32,u"MissionMode");
  }
  const auto state=pdz_update::Poll();
  const std::array<std::u16string,4> labels=updatePage==3?
    std::array<std::u16string,4>{u"PREVIOUS PAGE",u"NEXT PAGE",u"RELOAD",u"CHANGELOGS"}:updatePage==1?
    std::array<std::u16string,4>{u"GAME OPTIONS",u"EXTENDED OPTIONS",u"",u"OPTIONS"}:
    std::array<std::u16string,4>{state.phase=="ready"?u"RESTART NOW":state.phase=="available"?u"DOWNLOAD UPDATE":u"CHECK AGAIN",
      state.phase=="ready"?u"WAIT":u"REDOWNLOAD",u"CHANGELOGS",u"CHECK FOR UPDATES"};
  for(unsigned i=0;i<4;++i)if(GetText(call,updateControls[i],base)!=labels[i])SetText(call,updateControls[i],labels[i],base);
}
void CloseUpdates(PPCContext& call,uint8_t* base){
  pdz_update::Wait();updatePage=0;updateBack=false;
  for(unsigned i=0;i<4;++i)if(Element(call,updateControls[i],base))SetText(call,updateControls[i],updateOriginal[i],base);
  UpdateNavigation(call,base,updateControls[0],32,u"combat arena");
  UpdateNavigation(call,base,updateControls[1],28,u"MissionMode");
  UpdateNavigation(call,base,updateControls[1],32,u"Options");
  ShowUpdateEntry(call,base,true);
  call.r3.u64=updateControls[2];call.r4.u64=255;sub_8278F328(call,base);
}
void BackUpdates(PPCContext& call,uint8_t* base){
  if(updatePage==pdz_menu::Progression||updatePage==pdz_menu::Cheats){
    updatePage=pdz_menu::Closed;updateBack=false;return;
  }
  if(extendedFromPause){
    extendedFromPause=false;updatePage=pdz_menu::Closed;updateBack=false;
    if(Element(call,pauseExtendedEntry,base)){
      call.r3.u64=pauseExtendedEntry;call.r4.u64=255;sub_8278F328(call,base);
    }
    return;
  }
  if(updatePage==4){updatePage=1;UpdateLabels(call,base);return;}
  if(updatePage!=3){CloseUpdates(call,base);return;}
  updatePage=2;UpdateLabels(call,base);
  call.r3.u64=updateControls[2];call.r4.u64=255;sub_8278F328(call,base);
}
bool UpdatePress(PPCContext& call,uint8_t* base,uint32_t control,uint32_t message,uint32_t handle,std::u16string_view id){
  if(!updatePage){
    if(id==u"PauseExtendedOptions"&&PauseMenuOwner(Element(call,handle,base),base)){
      extendedFromPause=true;updateBack=false;updatePage=pdz_menu::Extended;return true;
    }
    if(id==u"ExitGame"&&!choosing){
      if(auto* rt=rex::Runtime::instance())if(auto* window=rt->display_window()){
        window->app_context().CallInUIThreadDeferred([]{
          if(auto* runtime=rex::Runtime::instance())if(auto* current=runtime->display_window())current->RequestClose();
        });
      }
      return true;
    }
    if((id!=u"CheckForUpdates"&&id!=u"Options")||choosing)return false;
    const auto out=call.r1.u32+80;REX_STORE_U32(out,0);
    call.r3.u64=handle;call.r4.u64=out;sub_8278A450(call,base);
    const auto parent=REX_LOAD_U32(out);
    std::array<uint32_t,4> found{Child(call,parent,u"MissionMode",base),Child(call,parent,u"combat arena",base),Child(call,parent,u"Options",base),Child(call,parent,u"header1",base)};
    for(auto& h:found){if(!h||!Element(call,h,base))return false;call.r3.u64=h;sub_8277BE58(call,base);h=call.r3.u32;}
    updateControls=found;originalOptionsControl=control;
    for(unsigned i=0;i<4;++i)updateOriginal[i]=GetText(call,found[i],base);
    updatePage=id==u"Options"?1:2;if(updatePage==2)pdz_update::Check();ShowUpdateEntry(call,base,false);UpdateLabels(call,base);
    call.r3.u64=found[0];call.r4.u64=255;sub_8278F328(call,base);return true;
  }
  if(pdz_menu::Overlay())return true;
  const auto back=[&]{BackUpdates(call,base);};
  if(id==u"BackButton"){back();return true;}
  for(unsigned i=0;i<3;++i)if(handle==updateControls[i]){
    if(updatePage==3){
      if(i==0&&changelogPage) --changelogPage;
      else if(i==1&&changelogPage+1<changelogPages.size()) ++changelogPage;
      else if(i==2){changelogPages=pdz_update::ReadChangelog();changelogPage=0;}
    }else if(updatePage==1){
      if(i==0){CloseUpdates(call,base);call.r3.u64=originalOptionsControl;call.r4.u64=message;__imp__sub_8279CA28(call,base);}
      else if(i==1){updatePage=4;UpdateLabels(call,base);}
      else back();
    }else{
      const auto state=pdz_update::Poll();
      if(i==0){if(state.phase=="ready")pdz_update::Restart();else if(state.phase=="available")pdz_update::Download();else pdz_update::Check();}
      else if(i==1&&state.phase=="ready")pdz_update::Wait();
      else if(i==1)pdz_update::Redownload();
      else {
        pdz_update::Wait();changelogPages=pdz_update::ReadChangelog();changelogPage=0;updatePage=3;
      }
      if(updatePage)UpdateLabels(call,base);
    }
    return true;
  }
  return false;
}
// The Extended options are open over the game's pause menu (the frozen frame can
// preview camera and view model settings).
bool PauseMenuExtended(uint8_t* base){
  const uint32_t session=REX_LOAD_U32(0x82D6BFD8);
  return Valid(session,1)&&REX_LOAD_U8(session)!=0&&extendedFromPause;
}
// Refresh only the frozen player's projection, never the simulation or camera
// animation. This follows the projection tail of retail sub_8220C3F8.
void PreviewPausedFov(PPCContext& call,uint8_t* base){
  static uint32_t lastCamera=0;
  static float lastSetting=58.f;
  const float setting=static_cast<float>(REXCVAR_GET(pdz_fov));
  if(!std::isfinite(setting)||setting<40.f||setting>120.f)return;
  const uint32_t camera=REX_LOAD_U32(0x82D69048);
  const uint32_t session=REX_LOAD_U32(0x82D6BFD8);
  const bool paused=Valid(session,1)&&REX_LOAD_U8(session)!=0;
  if(!paused||!extendedFromPause||camera!=lastCamera){
    lastCamera=camera;lastSetting=setting;return;
  }
  if(setting==lastSetting||!Valid(camera,0x444))return;
  const uint32_t renderCamera=REX_LOAD_U32(camera+60);
  if(!Valid(renderCamera,496)||!Valid(REX_LOAD_U32(renderCamera+16),144))return;
  const auto readFloat=[&](uint32_t p){return std::bit_cast<float>(REX_LOAD_U32(p));};
  // Retain the zoom ratio of the paused view instead of forcing an unzoomed FOV.
  const float fov=readFloat(camera+1088)*setting/lastSetting;
  if(!std::isfinite(fov)||fov<=0.f||fov>=180.f)return;
  const float half=readFloat(0x820EAE48);
  call.f1.f64=fov*half;call.f2.f64=readFloat(0x820EBC0C);
  sub_82654938(call,base);
  const float projection=float(call.f1.f64)*readFloat(0x820EAE4C)*half;
  if(!std::isfinite(projection)||projection<=0.f)return;
  REX_STORE_U32(camera+1088,std::bit_cast<uint32_t>(fov));
  REX_STORE_U32(renderCamera+68,std::bit_cast<uint32_t>(projection));
  REX_STORE_U8(renderCamera+84,1);
  call.r3.u64=renderCamera;call.r4.u64=camera+1024;
  sub_82653588(call,base);
  lastSetting=setting;
}
void UpdateTick(PPCContext& ctx,uint8_t* base,uint32_t rendered){
  if(busy)return;
  auto call=ctx;call.r1.u32-=1536;if(!Valid(call.r1.u32,1536))return;
  if(updatePage==pdz_menu::Progression||updatePage==pdz_menu::Cheats){
    const int challenge=pdz_menu::challenge_request.exchange(-1);
    if(challenge>=0)pdz_challenge::Select(unsigned(challenge));
    if(updateBack.exchange(false))BackUpdates(call,base);
    return;
  }
  PreviewPausedFov(call,base);
  pdz_view_model::PreviewPaused(base,PauseMenuExtended(base));
  const auto element=Element(call,rendered,base);if(!Valid(element,44))return;
  const auto id=ReadText(REX_LOAD_U32(element+4),base);
  if(id==u"buttonAbandon"&&!updatePage&&PauseMenuOwner(element,base)){
    busy=true;EnsurePauseExtendedEntry(call,base,rendered);busy=false;
  }
  if(id==u"Options"&&!updatePage&&!choosing&&!style_away){
    busy=true;EnsureUpdateEntry(call,base,rendered);EnsureExitEntry(call,base);ShowUpdateEntry(call,base,true);busy=false;
  }
  if(choosing&&updateEntry){busy=true;ShowUpdateEntry(call,base,false);busy=false;}
  static auto mainSeen=std::chrono::steady_clock::time_point{};
  if(id==u"MissionMode"&&!choosing&&!style_away)mainSeen=std::chrono::steady_clock::now();
  if(!updatePage&&((id!=u"location text"&&id!=u"level name")||choosing||std::chrono::steady_clock::now()-mainSeen>std::chrono::milliseconds(100)))return;
  busy=true;
  if(updatePage&&updateBack.exchange(false))BackUpdates(call,base);
  if(updatePage)UpdateLabels(call,base);
  if(pdz_menu::Overlay()){busy=false;return;}
  if(id==u"level name"||id==u"location text"){
    call.r3.u64=rendered;sub_8277BE58(call,base);const auto handle=call.r3.u32;
    if(updatePage){
      const auto s=pdz_update::Poll();
      auto text=id==u"level name"?(updatePage==1?u"OPTIONS":u"CHECK FOR UPDATES"):updatePage==1?u"Choose Game Options or Extended Options.":UpdateText(s.message);
      if(updatePage==3){
        text=id==u"level name"?u"CHANGELOGS "+UpdateText(std::to_string(changelogPage+1))+u" / "+UpdateText(std::to_string(changelogPages.size())):
          changelogPages.empty()?u"No release notes yet.":changelogPages[changelogPage];
      }
      if(updatePage==2&&id==u"location text"){
        if(s.phase=="downloading")text+=u" "+UpdateText(std::to_string(s.percent))+u"%";
        if(s.seconds>=0)text+=u" Restarting in "+UpdateText(std::to_string(s.seconds))+u" seconds.";
      }
      if(GetText(call,handle,base)!=text)SetText(call,handle,text,base);
    }else {
      call.r3.u64=255;sub_82789AE8(call,base);
      static std::map<uint32_t,HelpText> entryHelp;
      const auto current=GetText(call,handle,base);
      // Query focus again because GetText changes the guest call registers.
      call.r3.u64=255;sub_82789AE8(call,base);
      if(call.r3.u32==updateEntry||call.r3.u32==exitEntry){
        const bool exitFocused=call.r3.u32==exitEntry;
        auto& saved=entryHelp[handle];
        if(current!=saved.displayed)saved.original=current;
        saved.displayed=exitFocused?(id==u"level name"?u"EXIT":u"Exit the game and return to the desktop."):
          (id==u"level name"?u"CHECK FOR UPDATES":u"Check for updates or redownload the latest release.");
        if(current!=saved.displayed)SetText(call,handle,saved.displayed,base);
      }else if(auto old=entryHelp.find(handle);old!=entryHelp.end()){
        if(current==old->second.displayed)SetText(call,handle,old->second.original,base);
        entryHelp.erase(old);
      }
    }
    if(!updatePage&&id==u"location text"&&pdz_update::Successful()){
      static auto shown=std::chrono::steady_clock::now();
      if(std::chrono::steady_clock::now()-shown<std::chrono::seconds(10))SetText(call,handle,u"Update successful",base);
      else pdz_update::Acknowledge();
    }
  }
  busy=false;
}
void BotCoopMenu(PPCContext& ctx,uint8_t* base,uint32_t rendered_handle) {
  static bool updating=false;
  if(updating)return;
  auto call=ctx;call.r1.u32-=1536;
  if(!Valid(call.r1.u32,1536))return;
  const auto element=Element(call,rendered_handle,base);
  if(!Valid(element,44))return;
  const auto id=ReadText(REX_LOAD_U32(element+4),base);
  call.r3.u64=rendered_handle;sub_8277BE58(call,base);
  const auto handle=call.r3.u32;
  if(id==u"Solo")solo_handle=handle;
  if(id==u"buttonLocal")local_coop_handle=handle;
  if(id==u"buttonLan") {
    const auto parent=REX_LOAD_U32(element+40);
    if(!Valid(parent,8)||ReadText(REX_LOAD_U32(parent+4),base)!=u"aid_darkxui_frontend_coop_connection")return;
    bot_coop_handle=handle;
    updating=true;
    if(GetText(call,handle,base)!=u"BOT CO-OP")SetText(call,handle,u"BOT CO-OP",base);
    updating=false;
  }
  if((id==u"level name"||id==u"location text")&&bot_coop_handle) {
    call.r3.u64=255;sub_82789AE8(call,base);
    if(call.r3.u32!=bot_coop_handle)return;
    const auto text=id==u"level name"?u"BOT CO-OP":u"Play coop offline with a bot ally.";
    updating=true;
    if(GetText(call,handle,base)!=text)SetText(call,handle,text,base);
    updating=false;
  }
}
bool ProgressionButton(PPCContext& call,uint8_t* base,uint32_t handle){
 const auto element=Element(call,handle,base);
 if(!Valid(element,44)||ReadText(REX_LOAD_U32(element+4),base)!=u"buttonLive")return false;
 const auto parent=REX_LOAD_U32(element+40);
 return Valid(parent,8)&&ReadText(REX_LOAD_U32(parent+4),base)==u"aid_darkxui_frontend_multi_connection";
}
void MultiplayerConnectionLabels(PPCContext& ctx,uint8_t* base,uint32_t rendered){
 if(!pdz_input::Supported()||busy)return;
 auto call=ctx;call.r1.u32-=1536;if(!Valid(call.r1.u32,1536))return;
 const auto element=Element(call,rendered,base);if(!Valid(element,44))return;
 const auto id=ReadText(REX_LOAD_U32(element+4),base);
 const auto connectionButton=[&](uint32_t e)->unsigned{
  if(!Valid(e,44))return 0;
  const auto parent=REX_LOAD_U32(e+40);
  if(!Valid(parent,8)||ReadText(REX_LOAD_U32(parent+4),base)!=u"aid_darkxui_frontend_multi_connection")return 0;
  const auto name=ReadText(REX_LOAD_U32(e+4),base);
  return name==u"buttonLan"?1:name==u"buttonLive"?2:0;
 };
 unsigned entry=connectionButton(element);
 const bool help=id==u"location text",title=id==u"level name";
 if(!entry&&(help||title)){
  call.r3.u64=255;sub_82789AE8(call,base);
  entry=connectionButton(Element(call,call.r3.u32,base));
 }
 if(!entry)return;
 const auto text=help?(entry==1?u"Complete 30 increasingly difficult challenges":u"Rank up, Prestige, and check your combat rating"):
                      (entry==1?u"CHALLENGES":u"PROGRESSION");
 call.r3.u64=rendered;sub_8277BE58(call,base);const auto handle=call.r3.u32;
 // Progression is a local career page; it does not require an online profile.
 busy=true;
 if(entry==2&&!help&&!title){
   call.r3.u64=handle;call.r4.u64=0x820AFA0C;call.r5.u64=1;call.r6.u64=0;sub_823B71C8(call,base);
 }
 if(GetText(call,handle,base)!=text)SetText(call,handle,text,base);
 busy=false;
}
// Mission scenes contain authored labels/art, independent of registry titles.
// Change their native properties only for the selected custom slot.
void SurfaceCard(PPCContext& ctx,uint8_t* base,uint32_t rendered_handle){
  static bool updating=false;
  if(updating)return;
  struct Saved {uint32_t element;std::u16string original,replacement;};
  static std::map<uint32_t,Saved> saved;
  const bool selected_surface=pdz_surface::Selected(base);
  if(!selected_surface&&saved.empty())return;
  auto call=ctx;call.r1.u32-=1536;
  if(!Valid(call.r1.u32,1536))return;
  const auto element=Element(call,rendered_handle,base);
  if(!Valid(element,44))return;
  const auto id=ReadText(REX_LOAD_U32(element+4),base);
  const bool picture=id==u"level pic1"||id==u"level pic2";
  if(!picture&&id!=u"mission number"&&id!=u"level name"&&id!=u"location text")return;
  bool card=false;
  for(auto parent=REX_LOAD_U32(element+40),depth=0u;
      parent&&depth<32&&Valid(parent,44);parent=REX_LOAD_U32(parent+40),++depth){
    if(ReadText(REX_LOAD_U32(parent+4),base).starts_with(u"aid_darkxui_frontend_level_")){card=true;break;}
  }
  if(!card)return;
  call.r3.u64=rendered_handle;sub_8277BE58(call,base);
  const auto handle=call.r3.u32,property=picture?0x820AF084u:0x82001184u;
  const auto current=GetText(call,handle,base,property);
  auto old=saved.find(handle);
  if(old!=saved.end()&&(old->second.element!=element||current!=old->second.replacement)){
    saved.erase(old);old=saved.end();
  }
  updating=true;
  if(selected_surface){
    const std::u16string replacement=picture?u"pdz_surface_card":
        id==u"mission number"?u"MISSION 14":
        id==u"level name"?u"SURFACE | COLD STORAGE":u"Arctic";
    if(current!=replacement){
      if(saved.size()>128)saved.clear();
      saved[handle]={element,current,replacement};
      SetText(call,handle,replacement,base,property);
    }
  }else if(old!=saved.end()){
    SetText(call,handle,old->second.original,base,property);saved.erase(old);
  }
  updating=false;
}
// Reuse the authored Mission Mode controls so mouse, pad and keyboard agree.
std::atomic<unsigned> cheatPage{0};
std::atomic<bool> cheatBack{false};
unsigned weaponPage=0;
std::array<uint32_t,4> cheatControls{};
uint32_t cheats_entry_handle=0;
std::array<std::u16string,4> cheatOriginal{};
void CheatLabels(PPCContext& call,uint8_t* base) {
 std::array<std::u16string,4> labels;
 if(cheatPage==1)labels={u"CHALLENGES",u"DISABLE CHALLENGE",u"CHEAT LIST",u"CHEATS"};
 else if(cheatPage==2)labels={u"WEAPON ONLY",u"DISABLE CHALLENGE",u"CHEAT LIST",u"CHALLENGES"};
 else {
  const auto i=weaponPage*2; const auto count=std::size(pdz_challenge::weapons);
  labels={std::u16string(pdz_challenge::weapons[i].name),
    i+1<count?std::u16string(pdz_challenge::weapons[i+1].name):u"BACK",
    u"NEXT WEAPONS",u"WEAPON ONLY"};
 }
 for(unsigned i=0;i<4;++i)SetText(call,cheatControls[i],labels[i],base);
 call.r3.u64=cheatControls[0];call.r4.u64=255;sub_8278F328(call,base);
}
void CloseCheats(PPCContext& call,uint8_t* base) {
 cheatPage=0;cheatBack=false;
 for(unsigned i=0;i<4;++i)if(Element(call,cheatControls[i],base))SetText(call,cheatControls[i],cheatOriginal[i],base);
}
void BackCheats(PPCContext& call,uint8_t* base) {
 cheatBack=false;
 if(cheatPage==3&&weaponPage) --weaponPage;
 else if(cheatPage>1)cheatPage=cheatPage-1;
 else {CloseCheats(call,base);return;}
 CheatLabels(call,base);
}
bool CheatPress(PPCContext& call,uint8_t* base,uint32_t handle,std::u16string_view id) {
 if(!cheatPage) {
  if(id!=u"Leaderboards")return false;
  updateBack=false;updatePage=pdz_menu::Cheats;return true;
  const auto out=call.r1.u32+80;REX_STORE_U32(out,0);
  call.r3.u64=handle;call.r4.u64=out;sub_8278A450(call,base);
  const auto parent=REX_LOAD_U32(out);
  std::array<uint32_t,4> found{Child(call,parent,u"Solo",base),Child(call,parent,u"CoOp",base),
   Child(call,parent,u"Leaderboards",base),Child(call,parent,u"header2",base)};
  for(auto& h:found) {
   if(!h||!Element(call,h,base))return false;
   call.r3.u64=h;sub_8277BE58(call,base);h=call.r3.u32;
  }
  cheatControls=found;
  for(unsigned i=0;i<4;++i)cheatOriginal[i]=GetText(call,found[i],base);
  cheatPage=1;weaponPage=0;CheatLabels(call,base);return true;
 }
 if(id==u"BackButton"){BackCheats(call,base);return true;}
 for(unsigned i=0;i<3;++i)if(handle==cheatControls[i]) {
  if(cheatPage<3) {
   if(i==0){cheatPage=cheatPage+1;weaponPage=0;CheatLabels(call,base);}
   else if(i==1){pdz_challenge::Select(0);CloseCheats(call,base);}
   else {return true;}
  }else if(i==2){weaponPage=(weaponPage+1)%((std::size(pdz_challenge::weapons)+1)/2);CheatLabels(call,base);}
  else {
   const auto index=weaponPage*2+i;
   if(index>=std::size(pdz_challenge::weapons)){BackCheats(call,base);return true;}
   pdz_challenge::Select(pdz_challenge::weapons[index].id);
   const auto solo=cheatControls[0];CloseCheats(call,base);
   pdz_coop::SelectBotCoop(false);
   call.r3.u64=solo;call.r4.u64=0;__imp__sub_8279C9A0(call,base);
  }
  return true;
 }
 return false;
}
void CheatTick(PPCContext& ctx,uint8_t* base,uint32_t rendered) {
 if(busy)return;
 auto call=ctx;call.r1.u32-=1536;if(!Valid(call.r1.u32,1536))return;
 const auto e=Element(call,rendered,base);if(!Valid(e,44))return;
 const auto id=ReadText(REX_LOAD_U32(e+4),base);
 call.r3.u64=rendered;sub_8277BE58(call,base);const auto handle=call.r3.u32;
 busy=true;
 if(cheatPage&&cheatBack)BackCheats(call,base);
 if(id==u"Leaderboards") {
  cheats_entry_handle=handle;
  if(!cheatPage&&GetText(call,handle,base)!=u"CHEATS")SetText(call,handle,u"CHEATS",base);
  // Like the offline System Link button, only change Enabled when necessary.
  // Reassigning it every render restarts native button state/hover transitions.
  const bool enabled=true;
  call.r3.u64=handle;call.r4.u64=0x820AFA0C;call.r5.u64=0;
  sub_823B6E08(call,base);
  if(bool(call.r3.u32)!=enabled) {
   call.r3.u64=handle;call.r4.u64=0x820AFA0C;call.r5.u64=enabled;call.r6.u64=0;
   sub_823B71C8(call,base);
  }
  // Focus visuals are the game's own: its button no longer greys itself out
  // again (sub_823D6B88 below), which kept restarting its animation.
 }
 // The entry keeps the Leaderboards button's info panel: give it the entry's
 // own words, by panel, so they also stay while it fades out.
 if(!cheatPage&&(id==u"level name"||id==u"location text")) {
  for(auto p=REX_LOAD_U32(e+40),depth=0u;p&&depth<32&&Valid(p,44);p=REX_LOAD_U32(p+40),++depth) {
   const auto panel=ReadText(REX_LOAD_U32(p+4),base);
   if(!panel.starts_with(u"aid_darkxui_frontend_info_"))continue;
   if(panel==u"aid_darkxui_frontend_info_leaderboards"&&Element(call,cheats_entry_handle,base)) {
    const auto text=id==u"level name"?u"CHEATS":u"Turn cheats on and choose challenges.";
    if(GetText(call,handle,base)!=text)SetText(call,handle,text,base);
   }
   break;
  }
 }
 if(cheatPage&&(id==u"level name"||id==u"location text")) {
  bool cheatList=false;
  if(cheatPage==1||cheatPage==2) {
   call.r3.u64=255;sub_82789AE8(call,base);
   cheatList=call.r3.u32==cheatControls[2];
   // Disabled entries retain their explanatory hover text without becoming selectable.
   const auto pointer=pdz_input::MenuPointer();
   const auto button=Element(call,cheatControls[2],base);
   if(pointer.active&&Valid(button,216)) {
    auto f=[&](unsigned offset){return std::bit_cast<float>(REX_LOAD_U32(button+offset));};
    const float x=pointer.x*1280.f-f(208),y=pointer.y*720.f-f(212);
    cheatList=cheatList||(x>=0&&y>=0&&x<=f(12)&&y<=f(16));
   }
  }
  const auto text=id==u"level name"?(cheatList?u"CHEATS":u"CHALLENGES"):
    (cheatList?u"Unlock cheats by beating target times, challenges, and achievements.":
     u"Choose one weapon and complete the story with it. New Pickups are disabled");
  if(GetText(call,handle,base)!=text)SetText(call,handle,text,base);
 }
 busy=false;
}

void Restore(PPCContext& call, uint8_t* base) {
  choosing = false; cancel = false; style_away = false;
  for (const auto& [handle, path] : portrait_paths)
    if (Element(call, handle, base)) SetText(call, handle, path.original, base, 0x820AF084);
  portrait_paths.clear();
  pdz_campaign::ReleasePortraits(call, base);
  for (const auto& [handle, text] : help_text)
    if (Element(call, handle, base)) SetText(call, handle, text.original, base);
  help_text.clear();
  for (unsigned i = 0; i < controls.size(); ++i)
    if (controls[i] && Element(call, controls[i], base)) SetText(call, controls[i], original_text[i], base);
  if (controls[0] && Element(call, controls[0], base)) {
    call.r3.u64 = controls[0]; call.r4.u64 = 255;
    sub_8278F328(call, base);
  }
}
// The info panel scene whose picture and text stand for each style. Reading it
// from the panel keeps the outgoing one unchanged while the next fades in.
int InfoStyle(std::u16string_view info) {
  return info == u"aid_darkxui_frontend_info_missionmode" ? 0 :
         info == u"aid_darkxui_frontend_info_combatarena" ? 1 :
         info == u"aid_darkxui_frontend_info_options" ? 2 : -1;
}
uint32_t StyleFocus(PPCContext& call, uint8_t* base) {
  call.r3.u64 = 255; sub_82789AE8(call, base);
  if (!call.r3.u32) { call.r3.u64 = 0; sub_82789AE8(call, base); }
  if (call.r3.u32) sub_8277BE58(call, base);
  return call.r3.u32;
}
bool InStyleScene(PPCContext& call, uint32_t handle, uint8_t* base) {
  const auto root = Element(call, scene, base);
  if (!root || !handle) return false;
  auto e = Element(call, handle, base);
  for (unsigned depth = 0; e && depth < 48 && Valid(e, 44); ++depth) {
    if (e == root) return true;
    e = REX_LOAD_U32(e + 40);
  }
  return false;
}
// The scene still is the one this screen relabelled (handles can be reused).
bool StyleSceneAlive(PPCContext& call, uint8_t* base) {
  const auto e = Element(call, controls[0], base);
  return Valid(e, 44) && ReadText(REX_LOAD_U32(e + 4), base) == u"MissionMode" && Element(call, scene, base);
}
void StyleDrop(PPCContext& call, uint8_t* base) {
  choosing = false; cancel = false; style_away = false;
  help_text.clear(); portrait_paths.clear();
  pdz_campaign::ReleasePortraits(call, base);
  REXLOG_INFO("PDZ game style screen closed with its menu");
}
void StyleReturn(PPCContext& call, uint8_t* base) {
  style_away = false; cancel = false; choosing = true;
  if (StyleFocus(call, base) != controls[selected]) {
    call.r3.u64 = controls[selected]; call.r4.u64 = 255;
    sub_8278F328(call, base);
  }
  REXLOG_INFO("PDZ game style screen returned to");
}
void StyleAwayTick(PPCContext& call, uint32_t rendered, uint8_t* base) {
  const auto e = Element(call, rendered, base);
  if (!Valid(e, 8)) return;
  if (!StyleSceneAlive(call, base)) { StyleDrop(call, base); return; }
  if (ReadText(REX_LOAD_U32(e + 4), base) == u"MissionMode") {
    call.r3.u64 = rendered; sub_8277BE58(call, base);
    if (call.r3.u32 != controls[0]) { StyleDrop(call, base); return; } // A new main menu.
  }
  const auto focus = StyleFocus(call, base);
  const bool inside = InStyleScene(call, focus, base);
  const auto now = std::chrono::steady_clock::now();
  if (!style_left) {
    if (focus && !inside) { style_left = true; style_released = false; style_left_at = now; }
  } else if (inside) {
    if (GetText(call, controls[3], base) == u"GAME STYLE") StyleReturn(call, base);
    else StyleDrop(call, base);
  } else if (!style_released && now - style_left_at > std::chrono::seconds(1)) {
    // The old panel is gone. Do not hold pictures while a mission can load;
    // they are loaded again when the panel comes back.
    style_released = true;
    pdz_campaign::ReleasePortraits(call, base);
    std::erase_if(help_text, [&](const auto& v) { return !Element(call, v.first, base); });
    std::erase_if(portrait_paths, [&](const auto& v) { return !Element(call, v.first, base); });
  }
}
void StyleOpacity(PPCContext& call, float value, uint8_t* base) {
  // XuiElement opacity, as its own SetOpacity stores it.
  for (const auto handle : {fade_scene, fade_panel})
    if (const auto e = handle ? Element(call, handle, base) : 0; Valid(e, 24))
      REX_STORE_U32(e + 20, std::bit_cast<uint32_t>(value));
}
void StartStyleFade(StyleFade kind, uint32_t scene_handle) {
  style_fade = kind; fade_scene = scene_handle; fade_panel = info_panel;
  style_fade_start = std::chrono::steady_clock::now();
}
bool Open(PPCContext& call, uint32_t control, uint32_t handle, uint8_t* base);
uint32_t opening_control = 0, opening_handle = 0;
void StyleFadeTick(PPCContext& call, uint8_t* base) {
  const float at = std::chrono::duration<float>(std::chrono::steady_clock::now() - style_fade_start).count() / kStyleFadeSeconds;
  if (style_fade == StyleFade::In) {
    StyleOpacity(call, std::clamp(at, .01f, 1.f), base);
    if (at >= 1.f) style_fade = StyleFade::None;
    return;
  }
  // Never 0: XUI does not draw such elements, and their contents change as they draw.
  StyleOpacity(call, std::clamp(1.f - at, .01f, 1.f), base);
  if (at < 1.f) return;
  const auto kind = style_fade;
  style_fade = StyleFade::In; style_fade_start = std::chrono::steady_clock::now();
  if (kind == StyleFade::Close) Restore(call, base);
  else if (Element(call, opening_handle, base)) Open(call, opening_control, opening_handle, base);
}
bool Open(PPCContext& call, uint32_t control, uint32_t handle, uint8_t* base) {
  const uint32_t out = call.r1.u32 + 80;
  call.r3.u64 = handle; call.r4.u64 = out; REX_STORE_U32(out, 0);
  sub_8278A450(call, base);
  scene = REX_LOAD_U32(out);
  controls = {Child(call, scene, u"MissionMode", base), Child(call, scene, u"combat arena", base),
              Child(call, scene, u"Options", base), Child(call, scene, u"header1", base)};
  for (auto h : controls) if (!h || !Element(call, h, base)) return false;
  for (unsigned i = 0; i < controls.size(); ++i) original_text[i] = GetText(call, controls[i], base);
  const std::array<std::u16string_view, 4> names{u"MODERN", u"ORIGINAL", u"CLASSIC", u"GAME STYLE"};
  for (unsigned i = 0; i < controls.size(); ++i) SetText(call, controls[i], names[i], base);
  mission_control = control; cancel = false; choosing = true; selected = 0;
  style_away = false;
  call.r3.u64 = controls[0]; call.r4.u64 = 255;
  sub_8278F328(call, base);
  REXLOG_INFO("PDZ native campaign style screen opened (scene {:08X})", scene);
  return true;
}

}

namespace pdz_campaign {
bool HideForCharacterPicker(PPCContext& ctx,uint8_t* base,uint32_t handle){
 if(pdz_menu::page.load()==pdz_menu::Results)return true;
 if(pdz_menu::page.load()==pdz_menu::Cheats)return true;
 if(pdz_menu::page.load()==pdz_menu::Progression){
  auto call=ctx;if(call.r1.u32<512)return false;call.r1.u32-=512;
  if(!Valid(call.r1.u32,512))return false;
  auto e=Element(call,handle,base);
  for(unsigned depth=0;e&&depth<48&&Valid(e,44);++depth){
   const auto id=ReadText(REX_LOAD_U32(e+4),base);
   if(id.starts_with(u"button")||id==u"BackButton"||id==u"location text"||id==u"level name")return true;
   e=REX_LOAD_U32(e+40);
  }
  return false;
 }
 if(updatePage&&!busy){
  auto call=ctx;call.r1.u32-=512;if(!Valid(call.r1.u32,512))return false;
  if(extendedFromPause){
    auto e=Element(call,handle,base);
    for(unsigned depth=0;e&&depth<48&&Valid(e,44);++depth){
      const auto id=ReadText(REX_LOAD_U32(e+4),base);
      if(id.starts_with(u"button")||id==u"PauseExtendedOptions")return true;
      e=REX_LOAD_U32(e+40);
    }
    return false;
  }
  std::array<uint32_t,4> hidden{};
  for(unsigned i=0;i<4;++i)hidden[i]=Element(call,updateControls[i],base);
  auto e=Element(call,handle,base);
  for(unsigned depth=0;e&&depth<48&&Valid(e,44);++depth){
   if(updatePage==1){if(e==hidden[2])return true;}
   else {
    for(auto h:hidden)if(h&&h==e)return true;
    const auto id=ReadText(REX_LOAD_U32(e+4),base);
    if(id==u"location text"||id==u"level name")return true;
   }
   e=REX_LOAD_U32(e+40);
  }
 }

 if(!mpMenu.open||busy)return false;
 auto call=ctx;call.r1.u32-=512;if(!Valid(call.r1.u32,512))return false;
 const auto root=Element(call,mpMenu.scene,base);
 auto e=Element(call,handle,base);if(!Valid(e,240)||e==root)return false;
 // Native option handlers can show their rows again every frame. Suppress
 // their render traversal as well as their visibility while the picker owns focus.
 for(unsigned depth=0;e&&depth<48&&Valid(e,240);++depth){
  const auto id=ReadText(REX_LOAD_U32(e+4),base);
  if(id.starts_with(u"MpCharacterRow"))return false;
  if(REX_LOAD_U32(e+40)==root)return true;
  e=REX_LOAD_U32(e+40);
 }
 return false;
}
bool BackKey(uint16_t key, uint16_t flags) {
  if(pdz_menu::KeyEvent(key,flags))return true;
  if(MpKey(key,flags))return true;
  if(updatePage&&key==0x5801){if(flags&1)updateBack=true;return true;}
  if(cheatPage&&key==0x5801){if(flags&1)cheatBack=true;return true;}
  if ((!choosing && style_fade != StyleFade::Open) || key != 0x5801) return false;
  if ((flags & 1) && choosing) cancel = true;
  return true;
}
void Tick(PPCContext& ctx, uint8_t* base, uint32_t rendered_handle) {
  if(pdz_results::pending.load() && pdz_menu::page.load()==pdz_menu::Closed) {
    auto call=ctx;call.r1.u32-=512;
    if(Valid(call.r1.u32,512)) {
      auto e=Element(call,rendered_handle,base);
      for(unsigned depth=0;e&&depth<48&&Valid(e,44);++depth) {
        const auto id=ReadText(REX_LOAD_U32(e+4),base);
        if(id==u"aid_darkxui_ingame_large_solo_aborted" ||
           id==u"aid_darkxui_ingame_small_solo_aborted" ||
           id==u"aid_darkxui_ingame_large_solo_debriefing") {
          pdz_results::pending=false;
          pdz_results::dismiss=false;
          pdz_menu::page=pdz_menu::Results;
          break;
        }
        e=REX_LOAD_U32(e+40);
      }
    }
  }
  MpTick(ctx,base,rendered_handle);
  UpdateTick(ctx,base,rendered_handle);
  CheatTick(ctx,base,rendered_handle);
  BotCoopMenu(ctx,base,rendered_handle);
  MultiplayerConnectionLabels(ctx,base,rendered_handle);
  SurfaceCard(ctx,base,rendered_handle);
  if (busy) return;
  auto call = ctx; call.r1.u32 -= 1536;
  if (!Valid(call.r1.u32, 1536)) return;
  if (const auto e = Element(call, rendered_handle, base);
      Valid(e, 44) && ReadText(REX_LOAD_U32(e + 4), base).starts_with(u"aid_darkxui_frontend_info_"))
    if (const auto panel = REX_LOAD_U32(e + 40); Valid(panel, 4)) info_panel = REX_LOAD_U32(panel);
  if (style_fade != StyleFade::None) { busy = true; StyleFadeTick(call, base); busy = false; }
  if (style_away) { busy = true; StyleAwayTick(call, rendered_handle, base); busy = false; }
  if (!choosing && !style_away) return;
  if (choosing && cancel.exchange(false)) {
    if (style_fade != StyleFade::Close) StartStyleFade(StyleFade::Close, scene);
    return;
  }
  const uint32_t element = Element(call, rendered_handle, base);
  if (!Valid(element, 44)) return;
  const auto id = ReadText(REX_LOAD_U32(element + 4), base);
  const bool portrait = id == u"level pic" || id == u"level pic1";
  if (id != u"level name" && id != u"location text" && !portrait) return;
  bool info = false;
  int info_style = -1;
  for (uint32_t p = REX_LOAD_U32(element + 40), depth = 0;
       p && depth < 32 && Valid(p, 44); p = REX_LOAD_U32(p + 40), ++depth) {
    if (const auto name = ReadText(REX_LOAD_U32(p + 4), base); name.starts_with(u"aid_darkxui_frontend_info_")) {
      info = true; info_style = InfoStyle(name); break;
    }
  }
  // The mission screens' own panels stay native.
  if (!info || (style_away && info_style < 0)) return;
  busy = true;
  call.r3.u64 = 255; sub_82789AE8(call, base);
  if (choosing) for (unsigned i = 0; i < 3; ++i) if (call.r3.u32 == controls[i]) selected = i;
  const unsigned shown = info_style < 0 ? selected : unsigned(info_style);
  call.r3.u64 = rendered_handle; sub_8277BE58(call, base);
  const uint32_t handle = call.r3.u32;
  if (portrait) {
    auto [it, fresh] = portrait_paths.try_emplace(handle);
    if (fresh) it->second.original = GetText(call, handle, base, 0x820AF084);
    if (!it->second.original.empty()) {
      constexpr std::u16string_view paths[]{u"pdz_style_modern", u"pdz_style_original", u"pdz_style_classic"};
      if (it->second.displayed != paths[shown]) {
        SetText(call, handle, paths[shown], base, 0x820AF084);
        it->second.displayed = paths[shown];
      }
    }
    busy = false;
    return;
  }
  auto [it, fresh] = help_text.try_emplace(handle);
  if (fresh) it->second.original = GetText(call, handle, base);
  constexpr std::u16string_view titles[]{u"MODERN", u"ORIGINAL", u"CLASSIC"};
  constexpr std::u16string_view descriptions[]{
      u"Full health regeneration. Checkpoint retries on every difficulty.",
      u"Original rules for the selected difficulty.",
      u"Checkpoints heal shock only. Death restarts the mission."};
  const auto text = id == u"level name" ? titles[shown] : descriptions[shown];
  if (it->second.displayed != text) {
    SetText(call, handle, text, base); it->second.displayed = text;
  }
  busy = false;
}

}

REX_HOOK_RAW(sub_8279CA28) {
  if (!busy && pdz_input::Supported() && Valid(ctx.r3.u32, 4) && Valid(ctx.r4.u32, 20) &&
      REX_LOAD_U32(ctx.r4.u32 + 4) == 2021) {
    const uint32_t control = ctx.r3.u32, message = ctx.r4.u32;
    const uint32_t payload = REX_LOAD_U32(message + 16);
    auto call = ctx; call.r1.u32 -= 1536;
    if (Valid(call.r1.u32, 1536) && Valid(payload, 12)) {
      // Class implementations hold alias handles; child lookups and focus use
      // the object's canonical handle. Compare the same identity throughout.
      call.r3.u64 = REX_LOAD_U32(control);
      sub_8277BE58(call, base);
      const uint32_t handle = call.r3.u32;
      const uint32_t element = Element(call, handle, base);
      const auto id = Valid(element, 8) ? ReadText(REX_LOAD_U32(element + 4), base) : u"";
      if(!routing_bot_coop&&(id==u"Solo"||id==u"buttonLocal"||id==u"buttonLive"))pdz_coop::SelectBotCoop(false);
      bool consumed = false;
      busy = true;
      // Back on the style screen before its focus was seen: continue as it.
      if (style_away && InStyleScene(call, handle, base)) {
        if (style_left) {
          if (StyleSceneAlive(call, base) && GetText(call, controls[3], base) == u"GAME STYLE") StyleReturn(call, base);
          else StyleDrop(call, base);
        } else consumed = true; // Leaving: the mission screen is opening.
      }
      if (consumed) {}
      else if ((style_fade == StyleFade::Open || style_fade == StyleFade::Close) &&
               InStyleScene(call, handle, base)) consumed = true;
      else if (ProgressionButton(call,base,handle)) {
        updateBack=false;updatePage=pdz_menu::Progression;consumed=true;
      }
      else if (MpPress(call,base,handle,id)) { consumed=true; }
      else if (UpdatePress(call,base,control,message,handle,id)) { consumed=true; }
      else if (CheatPress(call,base,handle,id)) { consumed=true; }
      else if (choosing) {
        if (id == u"BackButton") { StartStyleFade(StyleFade::Close, scene); consumed = true; }
        for (unsigned i = 0; choosing && i < 3; ++i) {
          if (handle != controls[i]) continue;
          constexpr int rules[] = {1, 0, 2};
          const uint32_t saved_handle = controls[0];
          uint32_t live_handle = 0;
          if (Valid(mission_control, 4)) {
            call.r3.u64 = REX_LOAD_U32(mission_control);
            sub_8277BE58(call, base);
            live_handle = call.r3.u32;
          }
          if (live_handle == saved_handle) {
            REXCVAR_SET(pdz_campaign_rules, rules[i]);
            selected = i;
            choosing = false; cancel = false; style_away = true; style_left = false;
            // Continue the original Missions button's navigation, using the
            // current press message and its native user/input information.
            call.r3.u64 = mission_control; call.r4.u64 = message;
            __imp__sub_8279CA28(call, base);
            REXLOG_INFO("PDZ native campaign style selected: {}", rules[i]);
          } else Restore(call, base);
          consumed = true;
        }
      } else if (id == u"MissionMode") {
        const uint32_t out = call.r1.u32 + 80;
        call.r3.u64 = handle; call.r4.u64 = out; REX_STORE_U32(out, 0);
        sub_8278A450(call, base);
        scene = REX_LOAD_U32(out);
        if (Child(call, scene, u"combat arena", base) && Child(call, scene, u"Options", base) &&
            Child(call, scene, u"header1", base)) {
          opening_control = control; opening_handle = handle;
          StartStyleFade(StyleFade::Open, scene);
          consumed = true;
        }
      }
      busy = false;
      if (consumed) { REX_STORE_U32(message + 8, 1); REX_STORE_U32(payload, 1); ctx.r3.u64 = 0; return; }
    }
  }
  __imp__sub_8279CA28(ctx, base);
}

// The authored LAN button remains in the Co-operative scene, but uses an
// offline campaign session. Let its own navigation notification run normally.
namespace {
bool IsBotButton(PPCContext& ctx,uint8_t* base,uint32_t handle) {
  auto call=ctx;call.r1.u32-=1536;
  call.r3.u64=handle;sub_8277BE58(call,base);
  return bot_coop_handle&&call.r3.u32==bot_coop_handle;
}
}
// TU3 supplies native DarkOps bots, census, allegiance and round lives.
REX_EXTERN(__imp__sub_823FF3B0);
REX_HOOK_RAW(sub_823FF3B0) {
  if(pdz_input::Supported()&&Valid(ctx.r3.u32,12)){
    auto call=ctx;if(call.r1.u32>=1536){call.r1.u32-=1536;
      if(Valid(call.r1.u32,1536)&&ProgressionButton(call,base,REX_LOAD_U32(ctx.r3.u32+4))){
        call.r3.u64=REX_LOAD_U32(ctx.r3.u32+4);call.r4.u64=0x820AFA0C;
        call.r5.u64=1;call.r6.u64=0;sub_823B71C8(call,base);ctx.r3.u64=0;return;
      }
    }
  }
  // The repurposed Leaderboards entry must not be disabled by retail's
  // network/profile gate between CheatTick and the native pointer hit test.
  if(cheats_entry_handle&&Valid(ctx.r3.u32,12)) {
    auto call=ctx;call.r1.u32-=1536;
    if(Valid(call.r1.u32,1536)) {
      call.r3.u64=REX_LOAD_U32(ctx.r3.u32+4);sub_8277BE58(call,base);
      const auto handle=call.r3.u32;
      const auto element=Element(call,handle,base);
      if(handle==cheats_entry_handle&&Valid(element,8)&&ReadText(REX_LOAD_U32(element+4),base)==u"Leaderboards") {
        const bool enabled=true;
        call.r3.u64=handle;call.r4.u64=0x820AFA0C;call.r5.u64=0;sub_823B6E08(call,base);
        if(bool(call.r3.u32)!=enabled) {
          call.r3.u64=handle;call.r4.u64=0x820AFA0C;call.r5.u64=enabled;call.r6.u64=0;sub_823B71C8(call,base);
        }
        ctx.r3.u64=0;return;
      }
    }
  }
  if(Valid(ctx.r3.u32,12)&&IsBotButton(ctx,base,REX_LOAD_U32(ctx.r3.u32+4))) {
    auto call=ctx;call.r1.u32-=1536;
    const auto handle=REX_LOAD_U32(ctx.r3.u32+4);
    call.r3.u64=handle;call.r4.u64=0x820AFA0C;call.r5.u64=0;
    sub_823B6E08(call,base);
    if(!call.r3.u32) {
      call.r3.u64=handle;call.r4.u64=0x820AFA0C; // Enabled
      call.r5.u64=1;call.r6.u64=0;sub_823B71C8(call,base);
    }
    ctx.r3.u64=0;return;
  }
  __imp__sub_823FF3B0(ctx,base);
}
// SingleLeaderboardButton asks this on a timer and enables or greys itself out
// to match: whether an online profile is signed in. The entry opens Cheats.
REX_EXTERN(__imp__sub_823D6B88);
REX_HOOK_RAW(sub_823D6B88) {
  if(cheats_entry_handle&&Valid(ctx.r3.u32,8)) {
    auto call=ctx;call.r1.u32-=1536;
    if(Valid(call.r1.u32,1536)) {
      call.r3.u64=REX_LOAD_U32(ctx.r3.u32+4);sub_8277BE58(call,base);
      if(call.r3.u32==cheats_entry_handle) {
        static bool logged=false;
        if(!logged){logged=true;REXLOG_INFO("Cheats entry stays enabled");}
        ctx.r3.u64=1;return;
      }
    }
  }
  __imp__sub_823D6B88(ctx,base);
}
REX_EXTERN(__imp__sub_823FF4C8);
REX_HOOK_RAW(sub_823FF4C8) {
  if(pdz_input::Supported()&&Valid(ctx.r3.u32,12)){
    auto call=ctx;if(call.r1.u32>=1536){call.r1.u32-=1536;
      if(Valid(call.r1.u32,1536)&&ProgressionButton(call,base,REX_LOAD_U32(ctx.r3.u32+4))){
        updateBack=false;updatePage=pdz_menu::Progression;ctx.r3.u64=0;return;
      }
    }
  }
  if(Valid(ctx.r3.u32,12)&&IsBotButton(ctx,base,REX_LOAD_U32(ctx.r3.u32+4))) {
    auto call=ctx;call.r1.u32-=1536;
    pdz_coop::SelectBotCoop(true);REXCVAR_SET(pdz_coop_ally,true);
    call.r3.u64=79;call.r4.u64=pdz_coop::NativePartnerSelected()?1:0;sub_823B8AD8(call,base);
    call.r3.u64=80;call.r4.u64=0;sub_823B8AD8(call,base);
    // Action 78 updates the pending configuration, while this scene checks
    // the live session immediately for a second local controller.
    const auto session=REX_LOAD_U32(0x82D6BFD8);
    if(Valid(session,44))REX_STORE_U32(session+40,pdz_coop::NativePartnerSelected()?1:0);
    REXLOG_INFO("PDZ Bot Co-op: local offline connection selected");
    ctx.r3.u64=0;return;
  }
  __imp__sub_823FF4C8(ctx,base);
}

REX_HOOK_RAW(sub_8279C9A0) {
  if(bot_coop_handle&&local_coop_handle&&IsBotButton(ctx,base,ctx.r3.u32)) {
    ctx.r3.u64=local_coop_handle;
    REXLOG_INFO("PDZ Bot Co-op: local scene notification");
  }
  __imp__sub_8279C9A0(ctx,base);
}

// This authored Co-operative scene behavior starts timer 1101 and opens the
// second-controller identification dialog. A bot has no controller to identify.
REX_EXTERN(__imp__sub_823CB738);
REX_HOOK_RAW(sub_823CB738) {
  if(pdz_coop::NativePartnerSelected()) {
    // Let the native controller scan run. The SDK supplies controller 1;
    // do not fabricate a profile pointer or fall back to Player 1.
    __imp__sub_823CB738(ctx,base);
    return;
  }
  if(pdz_coop::BotCoopSelected()&&Valid(ctx.r3.u32,24)) {
    REX_STORE_U8(ctx.r3.u32+20,0);
    REXLOG_INFO("PDZ Bot Co-op: bypassed second-controller identification");
    ctx.r3.u64=0;return;
  }
  __imp__sub_823CB738(ctx,base);
}

// Bot loadout temporarily mirrors the primary profile. Never return a missing
// Player 2 profile to the native loadout editor (it dereferences +9444).
REX_EXTERN(__imp__sub_82508B40);
REX_HOOK_RAW(sub_82508B40) {
  if(pdz_coop::BotCoopSelected()&&!pdz_coop::NativePartnerSelected()) {
    constexpr uint32_t users=0x82E74070;
    const auto primary=REX_LOAD_U8(users+20);
    const auto secondary=REX_LOAD_U8(users+21);
    if(primary<4&&(ctx.r3.u32==secondary||ctx.r3.u32==255))ctx.r3.u64=primary;
  }
  const auto requested_profile=ctx.r3.u32;
  __imp__sub_82508B40(ctx,base);
  const auto primary=REX_LOAD_U8(0x82E74070+20);
  if(requested_profile==(primary==255?0:primary)) {
    std::array<std::array<unsigned char,8>,14> records{};
    const auto profile=ctx.r3.u32;
    if(Valid(profile,8036+14*12))
      for(unsigned mission=0;mission<14;++mission)
        for(unsigned difficulty=0;difficulty<8;++difficulty)
          records[mission][difficulty]=REX_LOAD_U8(profile+8036+mission*12+difficulty);
    pdz_custom::campaign_unlocked=pdz_custom::DarkCampaignComplete(records);
  }
  pdz_challenge::ForceLoadout(base,ctx.r3.u32);
}
REX_EXTERN(__imp__sub_823A2A00);
REX_HOOK_RAW(sub_823A2A00) {
  __imp__sub_823A2A00(ctx,base);
  if(pdz_coop::BotCoopSelected()&&!pdz_coop::NativePartnerSelected()&&ctx.r3.u32==255) {
    const auto primary=REX_LOAD_U8(0x82E74070+20);
    if(primary<4)ctx.r3.u64=primary;
  }
}

// The local co-op launch behavior requires users[1], even after its controller
// prompt is bypassed. Bot co-op uses one human profile and one rendered player,
// so launch through the native single-player behavior instead.
REX_EXTERN(__imp__sub_823CB0A8);
// The virtual partner has an ephemeral profile. Choose the native "continue
// without saving" transition before its controller-owned save prompt opens.
// This is the same state/flag pair used by sub_8250F220, scoped to guest 1.
REX_EXTERN(__imp__sub_8250EDE8);
REX_HOOK_RAW(sub_8250EDE8) {
  if(pdz_coop::NativePartnerSelected()&&ctx.r4.u32==2&&
     Valid(ctx.r3.u32,12757)&&REX_LOAD_U32(ctx.r3.u32+9960)==1) {
    REX_STORE_U8(ctx.r3.u32+9953,0);
    ctx.r4.u64=29;
    REXLOG_INFO("Native Bot Co-op: guest continuing without save storage");
  }
  __imp__sub_8250EDE8(ctx,base);
}
REX_HOOK_RAW(sub_823CB0A8) {
  if(pdz_coop::NativePartnerSelected()) {
    constexpr uint32_t users=0x82E74070;
    const auto primary=REX_LOAD_U8(users+20),secondary=REX_LOAD_U8(users+21);
    auto lookup=ctx;lookup.r1.u32-=1536;lookup.r3.u64=primary;
    __imp__sub_82508B40(lookup,base);const auto first=lookup.r3.u32;
    lookup.r3.u64=secondary;__imp__sub_82508B40(lookup,base);const auto second=lookup.r3.u32;
    if(primary!=0||secondary!=1||first==second||!Valid(first,11112)||!Valid(second,11112)||
       REX_LOAD_U32(first+11100)!=30||REX_LOAD_U32(second+11100)!=30) {
      REXLOG_WARN("Native Bot Co-op: waiting for distinct profiles (users {} {}, profiles {:08X} {:08X})",primary,secondary,first,second);
      ctx.r3.u64=0;return;
    }
    REXLOG_INFO("Native Bot Co-op: launching native partner with separate profile {:08X}",second);
    __imp__sub_823CB0A8(ctx,base);return;
  }
  if(pdz_coop::BotCoopSelected()) {
    REXLOG_INFO("PDZ Bot Co-op: starting mission with primary player profile");
    sub_82406FC0(ctx,base);
    return;
  }
  __imp__sub_823CB0A8(ctx,base);
}

// Native event 2021 can reach a cached scene while the host options overlay
// owns input. The original handler dereferences a failed player-menu lookup
// at 823FC278 (+1152), as confirmed by the 2026-10-11 crash dump.
// Preserve its successful path, but ignore overlay input and missing objects.
REX_HOOK_RAW(sub_824071D8) {
  if(pdz_menu::Overlay()){ctx.r3.u64=0;return;}
  const uint32_t owner=ctx.r3.u32,handled=ctx.r5.u32;
  auto call=ctx;call.r1.u32-=256;
  ctx.r3.u64=0;
  if(!Valid(owner,8)||!Valid(call.r1.u32,256)||!Valid(handled,4))return;
  const uint32_t scratch=call.r1.u32+80;
  REX_STORE_U32(scratch,0);
  call.r3.u64=REX_LOAD_U32(owner+4);call.r4.u64=scratch;
  sub_8278A450(call,base);
  call.r3.u64=REX_LOAD_U32(scratch);
  sub_8278DC08(call,base);
  const uint32_t sceneObject=call.r3.u32;
  sub_8277B718(call,base);
  if(!call.r3.u32)return;
  REX_STORE_U32(scratch+4,REX_LOAD_U32(owner+4));
  call.r3.u64=scratch+4;call.r4.u64=REX_LOAD_U32(scratch+4);
  sub_823B7BF0(call,base);
  if(!Valid(call.r3.u32,4)||REX_LOAD_U32(call.r3.u32))return;
  call.r3.u64=sceneObject;
  sub_82789BB0(call,base);
  sub_823B4830(call,base);
  if(!Valid(call.r3.u32,1684)){
    REXLOG_WARN("Ignored native menu event with no matching player-menu object");
    return;
  }
  const uint32_t index=REX_LOAD_U32(call.r3.u32+1680)&255;
  call.r3.u64=index<4?REX_LOAD_U32(0x82E2F594+index*4):0;
  call.r4.u64=0;
  sub_823A92F8(call,base);
  REX_STORE_U32(handled,1);
}

// Native state 24 finalizes these records before entering the mission-over
// scene. Copy the result after that calculation; never alter the native stats.
REX_HOOK_RAW(sub_82231CE0) {
  const auto profile=ctx.r3.u32;
  const auto session=REX_LOAD_U32(0x82D6BFD8);
  const bool completed=(REX_LOAD_U8(0x82E426F8)&3)==1;
  __imp__sub_82231CE0(ctx,base);
  if(!pdz_input::Supported() || !completed || !Valid(session,44) ||
     REX_LOAD_U32(session+40)!=0 || !Valid(profile,7363))return;
  pdz_results::Summary s{};
  s.completed=true;
  s.mission=REX_LOAD_U8(session+25);
  s.difficulty=REX_LOAD_U32(session+4);
  s.campaign_style=unsigned(REXCVAR_GET(pdz_campaign_rules));
  s.time_cs=REX_LOAD_U32(profile+5464);
  s.kills=REX_LOAD_U32(profile+5416)+REX_LOAD_U32(profile+5420);
  s.shots=REX_LOAD_U32(profile+5468);
  s.head_hits=REX_LOAD_U32(profile+5472);
  s.body_hits=REX_LOAD_U32(profile+5476);
  s.limb_hits=REX_LOAD_U32(profile+5480);
  auto call=ctx;call.r1.u32-=1536;
  if(Valid(call.r1.u32,1536)) {
    sub_82276F20(call,base);
    if(Valid(call.r3.u32,236))
      s.target_seconds=REX_LOAD_U32(call.r3.u32+224+4*std::min(s.difficulty,2u));
  }
  // The native debriefing's stored overall-best record uses this same layout.
  if(s.mission<44) {
    const auto best=REX_LOAD_U32(profile+24+s.mission*120+48);
    s.best_cs=best?std::min(best,s.time_cs):s.time_cs;
  }
  s.newly_unlocked=pdz_cheats::progress.Complete(s);
  if(pdz_results::CanAnnounceDanceReward(s))
    if(auto* kernel=rex::system::kernel_state()) {
      const auto unlocked=kernel->achievements().GetUnlockTime(pdz_dance::Achievement);
      if(pdz_dance::reward_progress.Pending(unlocked))s.dance_reward_time=unlocked;
    }
  if(pdz_results::CanAnnounceSelfShotReward(s))
    if(auto* kernel=rex::system::kernel_state()) {
      const auto unlocked=kernel->achievements().GetUnlockTime(pdz_self_shot::Achievement);
      if(pdz_self_shot::reward_progress.Pending(unlocked))s.self_shot_reward_time=unlocked;
    }
  if(pdz_results::CanAnnounceDkModeReward(s))
    if(auto* kernel=rex::system::kernel_state()) {
      const auto unlocked=kernel->achievements().GetUnlockTime(pdz_dk_mode::Achievement);
      if(pdz_dk_mode::reward_progress.Pending(unlocked))s.dk_mode_reward_time=unlocked;
    }
  {std::lock_guard lock(pdz_results::mutex);pdz_results::summary=s;}
  pdz_results::pending=true;
  REXLOG_INFO("PD summary captured: mission {} time {}cs target {}s, Invincibility reward {}, Invisibility reward {}, DK Mode reward {}",
      s.mission,s.time_cs,s.target_seconds,s.dance_reward_time!=0,s.self_shot_reward_time!=0,s.dk_mode_reward_time!=0);
}

REX_HOOK_RAW(sub_82231178) {
  pdz_mission_clock::milliseconds=-1; pdz_mission_clock::elapsed=0.0;
  pdz_results::pending=false;
  if(pdz_menu::page.load()==pdz_menu::Results)pdz_menu::page=pdz_menu::Closed;
  __imp__sub_82231178(ctx,base);
}



// PlayerStatsPostgame's native population callback (vtable 820B0F3C + 12).
// Observe after the original; never replace its native statistics work.
REX_EXTERN(__imp__sub_823E7330);
REX_HOOK_RAW(sub_823E7330) {
  __imp__sub_823E7330(ctx,base);
  if(pdz_input::Supported())pdz_progression::career.FinishMatch();
}

namespace pdz_mission_clock {
void Tick(uint8_t* base) {
  if(!pdz_input::Supported())return;
  const auto session=REX_LOAD_U32(0x82D6BFD8);
  if(!Valid(session,44)||REX_LOAD_U32(session+40)!=0){milliseconds=-1;return;}
  if(!pdz_input::WeatherVisible())return;
  const auto dt=std::bit_cast<float>(REX_LOAD_U32(0x82D6C050));
  if(!std::isfinite(dt)||dt<=0.f||dt>1.f)return;
  elapsed+=double(dt);
  if(elapsed<2147483.647)milliseconds.store(int(elapsed*1000.0),std::memory_order_relaxed);
}
}
