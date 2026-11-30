#include "mission_clock.h"
#include "cutscene_subtitles.h"
#include <cstdio>
#include "perfect_dark_zero_mode.h"
#include "mp_progression_runtime.h"
// perfectdarkzerorecomp - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once

#include <cstdlib>
#include <stdexcept>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/filesystem/devices/host_path_device.h>
#include <rex/system/gpu_plugin.h>

#include "debug_tools.h"
#include "game_cvars.h"
#include "nightclub_dance.h"
#include "render/engine/engine.h"
#include "game_patches.h"
#include "mousehook.h"
#include "input_settings.h"
#include "pd_menu_overlay.h"
#include "local_profiles.h"
#include "mp_characters.h"
#include "runtime_update_bridge.h"
#include "cheat_progress.h"
#include "dance_reward_progress.h"
#include "self_shot_reward.h"
#include "dk_mode_reward.h"
#include "debug_position.h"
#include "cheat_unlock_audio.h"
#include <rex/ui/keybinds.h>
#include <rex/input/input_system.h>
#include "utils.h"
#include "mod/third_person.h"
#include "achievement_popup.h"
#include "coop_ally.h"

#ifdef REXGLUE_ENABLE_PERF_COUNTERS
#include <rex/perf/counter.h>
#endif

// A non-interactive cinematic curtain. No ImGui window is created, so it
// neither captures input nor changes the native mission/menu focus.
class SurfaceIntroFade final : public rex::ui::ImGuiDialog {
 public:
  explicit SurfaceIntroFade(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}
 private:
  void OnDraw(ImGuiIO&) override {
    pdz_subtitles::Draw();
    const int missionMilliseconds=pdz_mission_clock::milliseconds.load(std::memory_order_relaxed);
    if(REXCVAR_GET(pdz_mission_timer)&&missionMilliseconds>=0&&pdz_input::CrosshairVisible()&&!pdz_surface::IntroCameraActive()) {
      char text[40];
      std::snprintf(text,sizeof(text),"%02d:%02d.%03d",missionMilliseconds/60000,(missionMilliseconds/1000)%60,missionMilliseconds%1000);
      const auto* viewport=ImGui::GetMainViewport();
      const float size=std::max(18.f,viewport->Size.y*.026f);
      const ImVec2 pos(viewport->Pos.x+viewport->Size.x*.04f,viewport->Pos.y+viewport->Size.y*.92f);
      auto* draw=ImGui::GetForegroundDrawList();
      draw->AddText(ImGui::GetFont(),size,{pos.x+1.5f,pos.y+1.5f},IM_COL32(0,0,0,230),text);
      draw->AddText(ImGui::GetFont(),size,pos,IM_COL32(120,205,255,255),text);
    }
    if(const int status=pdz_coop::SyncStatus()) {
      const char* text=status==2?"ALLY READY - fire for synchronized headshots":"ALLY MOVING INTO POSITION";
      const auto* viewport=ImGui::GetMainViewport();
      const float size=std::max(18.f,viewport->Size.y*.023f);
      const auto extent=ImGui::GetFont()->CalcTextSizeA(size,10000.f,0.f,text);
      const ImVec2 p(viewport->Pos.x+(viewport->Size.x-extent.x)*.5f,
                     viewport->Pos.y+viewport->Size.y*.76f);
      ImGui::GetForegroundDrawList()->AddText(ImGui::GetFont(),size,{p.x+1,p.y+1},IM_COL32(0,0,0,230),text);
      ImGui::GetForegroundDrawList()->AddText(ImGui::GetFont(),size,p,
          status==2?IM_COL32(100,240,190,255):IM_COL32(220,225,235,255),text);
    }
    const int caption=pdz_surface::IntroCaption();
    if(caption){
      const auto* viewport=ImGui::GetMainViewport();
      const char* text=caption==1?"dataDyne Arctic Research Station":"3 weeks later";
      const float size=viewport->Size.y*.055f;
      const ImVec2 position(viewport->Pos.x+viewport->Size.x*.07f,
          viewport->Pos.y+viewport->Size.y*.875f);
      auto* draw=ImGui::GetForegroundDrawList();
      const float outline=std::max(1.f,size*.045f);
      for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)if(x||y)
        draw->AddText(ImGui::GetFont(),size,ImVec2(position.x+x*outline,position.y+y*outline),
            IM_COL32(20,20,20,255),text);
      draw->AddText(ImGui::GetFont(),size,position,IM_COL32(255,255,255,255),text);
    }
    if(!pdz_surface::IntroCameraActive() && pdz_surface::ObjectiveNotificationSeconds()>0.f){
      const auto* viewport=ImGui::GetMainViewport();
      const char* text="OBJECTIVE B COMPLETED - Obtain safe key";
      const float size=std::max(20.f,viewport->Size.y*.027f);
      const auto extent=ImGui::GetFont()->CalcTextSizeA(size,10000.f,0.f,text);
      const ImVec2 position(viewport->Pos.x+(viewport->Size.x-extent.x)*.5f,viewport->Pos.y+viewport->Size.y*.18f);
      auto* draw=ImGui::GetForegroundDrawList();
      draw->AddRectFilled(ImVec2(position.x-16,position.y-10),ImVec2(position.x+extent.x+16,position.y+extent.y+10),IM_COL32(5,20,35,210),4.f);
      draw->AddText(ImGui::GetFont(),size,position,IM_COL32(120,255,150,255),text);
    }
    const float opacity=pdz_surface::IntroFadeOpacity();
    if(opacity<=0.f)return;
    const auto* viewport=ImGui::GetMainViewport();
    ImGui::GetForegroundDrawList()->AddRectFilled(viewport->Pos,
        ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),
        IM_COL32(0,0,0,int(opacity*255.f+.5f)));
  }
};

class PerfectdarkzerorecompApp : public rex::ReXApp
{
public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext &ctx)
  {
    return std::unique_ptr<PerfectdarkzerorecompApp>(new PerfectdarkzerorecompApp(ctx, "pdzmoddedtu3",
                                                                                  PPCImageConfig));
  }

  void OnKeyDown(rex::ui::KeyEvent& e) override {
    if(ImGui::GetCurrentContext() && ImGui::IsPopupOpen("",ImGuiPopupFlags_AnyPopupId))return;
    rex::ui::ProcessKeyEvent(e);
  }

  bool HasAppOverlay() const override {
    return input_settings_ || pdz_profiles::IsOpen() || pdz_menu::Overlay();
  }

  void OnPreSetup(rex::RuntimeConfig &config) override
  {
    std::string runtimeUpdateError;
    if (!pdz_update_bridge::Ensure(rex::filesystem::GetExecutableFolder(), runtimeUpdateError)) {
      REXLOG_ERROR("Runtime update incomplete: {}", runtimeUpdateError);
      throw std::runtime_error("Runtime update incomplete: " + runtimeUpdateError);
    }
    if (config.gpu_plugin.empty()) config.gpu_plugin = "xenos";
    std::string backend = REXCVAR_GET(graphics_backend);
    // Native is Vulkan-only. Keep old Xenos installs unchanged, and do not
    // carry their selected Direct3D API into an explicitly selected native run.
    if (config.gpu_plugin == "native") backend = "vulkan";
    if (backend != "any" && !config.gpu_plugin.empty())
    {
      config.graphics = rex::system::LoadGpuPlugin(config.gpu_plugin, backend);
      if (!config.graphics)
      {
        REXLOG_WARN("graphics_backend '{}' unavailable, falling back to automatic selection",
                    backend);
      }
    }
    // Object motion keeps the vertices of every scene draw that writes depth,
    // each in a power-of-two region of at least 64 (native object_motion.cpp).
    // The first-person hands and gun are drawn last, so a full frame skips them
    // first and they fall back to camera motion: with a changed view model FOV
    // they looked soft and ghosted (29 Nov 2026). Before the renderer starts;
    // a value the user set is kept. 8M entries: 320 MB.
    if (rex::cvar::GetFlagSource("native_scene_object_motion_vertices") == rex::cvar::Source::kDefault &&
        rex::cvar::SetFlagByName("native_scene_object_motion_vertices", "8388608"))
      REXLOG_INFO("Object motion: 8388608 vertices per frame, so the first-person hands and gun (drawn last) fit");
  }

  // void OnLoadXexImage(std::string& xex_image) override {}
  void OnPostLoadXexImage() override
  {
    pdz_dance::Register();
    pdz_self_shot::Register();
    pdz_dk_mode::Register();
    pdz::engine::Initialize();
    game_patches::ApplyEnabledPatches();
  }

  void OnPostSetup() override
  {
    // Read-only mod models live outside user settings and base-game assets.
    // This location is supported by the original in-game updater as well.
    const auto models = utils::RepoRoot() / "mod_assets/models";
    if (std::filesystem::is_directory(models)) {
      constexpr auto mount = "\\Device\\PdzModModels";
      auto device = std::make_unique<rex::filesystem::HostPathDevice>(mount, models, true);
      if (device->Initialize() && runtime()->file_system()->RegisterDevice(std::move(device)))
        runtime()->file_system()->RegisterSymbolicLink("klobb:", mount);
    }
    utils::LoadSettingsFiles();
    // The GPU plugin owns vsync and registers it after the first config load.
    // Older installs have only that switch. Respect an explicit presenter override.
    if (rex::cvar::GetFlagSource("present_vsync") == rex::cvar::Source::kDefault) {
      const auto sync = rex::cvar::GetFlagByName("vsync");
      if (!sync.empty()) rex::cvar::SetFlagByName("present_vsync", sync);
    }
    pdz_input::Attach(window());
    if (auto* input = runtime()->input_system()) {
      static_cast<rex::input::InputSystem*>(input)->SetActiveCallback([this] {
        const bool active = !HasInteractiveOverlay() &&
            ((!imgui_drawer() || !imgui_drawer()->HasDialogs()) ||
             !imgui_drawer()->GetIO().WantCaptureMouse);
        pdz_input::SetGameplayInputActive(active);
        return active;
      });
    }

#ifdef REXGLUE_ENABLE_PERF_COUNTERS
    // SDK exposes the perf_log_csv cvar but never wires it up; do it here so
    // --perf_log_csv=<path> actually produces per-frame CSV output.
    // Use GetFlagByName to avoid needing a cross-DLL declaration of the cvar.
    rex::perf::SetCsvLogPath(rex::cvar::GetFlagByName("perf_log_csv"));
#endif

    // Run debug tools only if enabled via hardware.toml (dev_debug_runtime = true)
    if (REXCVAR_GET(dev_debug_runtime))
    {
      debug_tools::PerformMissingFunctionScan();
      debug_tools::PerformStubSweep();
    }
  }

  void OnPreTerminateTitle() override {pdz::engine::Shutdown();}
  void OnShutdown() override
  {
    pdz::engine::Shutdown();
    pdz_progression::career.Shutdown();
    pdz_position::Shutdown();
    pdz_input::Detach();
    rex::ui::UnregisterBind("bind_pdz_input");
    rex::ui::UnregisterBind("bind_pdz_menu_mode");
    rex::ui::UnregisterBind("bind_pdz_profiles");
    pd_menu_.reset();
    profiles_.reset();
    surface_fade_.reset();
    input_settings_.reset();
#ifdef REXGLUE_ENABLE_PERF_COUNTERS
    rex::perf::FlushCsv();
#endif
  }

  void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override
  {
    third_person::RegisterBinds();
    pd_menu_=std::make_unique<pdz_menu::OverlayDialog>(drawer, immediate_drawer());
    surface_fade_=std::make_unique<SurfaceIntroFade>(drawer);
    profiles_ = pdz_profiles::MakeProfileDialog(drawer);
    rex::ui::RegisterBind("bind_pdz_profiles", "F9", "Local player profiles", [] {
      pdz_profiles::Toggle();
    });
    rex::ui::RegisterBind("bind_pdz_menu_mode", "F8", "Toggle mouse menu navigation", [] {
      if(ImGui::IsPopupOpen("",ImGuiPopupFlags_AnyPopupId))return;
      REXCVAR_SET(pdz_menu_mode, !REXCVAR_GET(pdz_menu_mode));
    });
    rex::ui::RegisterBind("bind_pdz_input", "F6", "PDZ mouse and FOV settings", [this, drawer] {
      if(ImGui::IsPopupOpen("",ImGuiPopupFlags_AnyPopupId))return;
      if (input_settings_) input_settings_.reset();
      else input_settings_ = std::make_unique<PdzInputSettings>(drawer);
    });
  }

  void OnConfigureFonts(ImFontAtlas* atlas) override
  {
    pdz_subtitles::Initialize(atlas);
    pdz_menu::BitmapFont::PrepareAtlas(atlas);
  }

  void OnConfigurePaths(rex::PathConfig &paths) override
  {
    const bool explicitUpdate=!rex::cvar::GetFlagByName("update_data_root").empty();
    const bool explicitUser=!rex::cvar::GetFlagByName("user_data_root").empty();
    const bool explicitCache=!rex::cvar::GetFlagByName("cache_root").empty();
    // --game_data_root / REX_GAME_DATA_ROOT still win: this cvar is read
    // before any config file loads, so it's already non-empty here if set.
    if (paths.game_data_root.empty())
    {
      paths.game_data_root = utils::RepoRoot() / "assets";
    }

    // Hardware/rendering settings become the SDK's primary config file, so
    // the in-game Settings overlay's "Save to config" also lands here.
    paths.config_path = utils::SettingsDir() / "hardware.toml";

    // Input mapping lives in its own file, loaded manually below (the SDK
    // only auto-loads the single path above).
    utils::LoadSettingsFiles();
    if (REXCVAR_GET(pdz_coop_native_partner)) {
      // Native-join development runs use their own saves, including Player 1.
      paths.user_data_root = utils::RepoRoot() / "native-coop-userdata";
      paths.cache_root = paths.user_data_root / "cache";
    }
    // CLI paths were resolved before settings loaded. When starting the EXE
    // directly, copy saved values into PathConfig rather than merely testing
    // whether the cvar is nonempty (which left UPDATE: unmounted).
    const auto resolveSaved=[](std::filesystem::path& path,const char* flag,
                              const std::filesystem::path& fallback,bool explicitPath){
      if(explicitPath)return;
      const auto saved=rex::cvar::GetFlagByName(flag);
      path=saved.empty()?fallback:std::filesystem::path(saved);
    };
    resolveSaved(paths.update_data_root,"update_data_root",utils::RepoRoot()/"update",explicitUpdate);
    resolveSaved(paths.user_data_root,"user_data_root",utils::RepoRoot()/"user",explicitUser || REXCVAR_GET(pdz_coop_native_partner));
    resolveSaved(paths.cache_root,"cache_root",paths.user_data_root/"cache",explicitCache || REXCVAR_GET(pdz_coop_native_partner));
    pdz_profiles::Configure(paths.user_data_root);
    pdz_mp::Configure(paths.user_data_root);
    pdz_cheats::progress.Configure(paths.user_data_root);
    pdz_dance::reward_progress.Configure(paths.user_data_root);
    pdz_self_shot::reward_progress.Configure(paths.user_data_root);
    pdz_dk_mode::reward_progress.Configure(paths.user_data_root);
    pdz_custom::Configure(paths.user_data_root);
    pdz_position::Configure(paths.user_data_root);
    pdz_progression::career.Configure(paths.user_data_root);
    pdz_cheats::unlock_audio.Configure(utils::RepoRoot()/"mod_assets"/"cheats"/"unlock.wav");
  }

  // Override virtual hooks for customization:
  // void OnPostInitLogging() override {}
  // void OnPreSetup(rex::RuntimeConfig& config) override {}
  // void OnLoadXexImage(std::string& xex_image) override {}
  // void OnPostLoadXexImage() override {}
  // void OnPostSetup() override {}
  // void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {}
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override;
  std::unique_ptr<rex::ui::AchievementNotificationDialog> CreateAchievementNotificationDialog() override {
    return std::make_unique<PdzAchievementPopup>(imgui_drawer(), achievements(), immediate_drawer());
  }
  // void OnShutdown() override {}
  // void OnConfigurePaths(rex::PathConfig& paths) override {}
private:
  std::unique_ptr<SurfaceIntroFade> surface_fade_;
  std::unique_ptr<PdzInputSettings> input_settings_;
  std::unique_ptr<rex::ui::ImGuiDialog> pd_menu_;
  std::unique_ptr<rex::ui::ImGuiDialog> profiles_;
};








