# Perfect Dark Zero Reinstated

## [Download the latest installer — 2.2 / v143](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller)

**[Download installer ZIP](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/download/PDZInstaller/Perfect.Dark.Zero.Reinstated.v143.zip)** · [Release notes and verification](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller) · [Current TU3 source backup](reinstated-tu3)

> **New update available: 2.2 (v143).** Already have Reinstated installed? You don't need to reinstall. Start the game and choose **Check for Updates** on the main menu: the in-game updater downloads and installs v143, and keeps your settings, saves, key bindings and earned progress. The installer is only for new installations, or if your copy cannot reach the menu.

v143 adds Joanna's **first-person body**, a **Field of view tab** with live **view model** settings, the **DK Mode** cheat, the **Intrusive Thoughts Wins Again** achievement with its Invisibility unlock, the Data Core scientists' shout and a first-person camera that follows Joanna while climbing. It fixes the smear of the hands and weapon at a changed view model field of view. In Nightclub, the **Original play style** no longer gets the mod's added enemies or later spawns. Gadget screens (the Locktopus' rings and lights) stay on the gadget at any view model field of view. The mouse wheel scrolls through weapons both ways while switching, and switching weapons puts the Locktopus away. The room behind an opening door no longer flickers to sky, and going into cover with the weapon raised near a wall no longer stops you from firing. Back from Mission Mode returns to Game Style, which fades like the other screens, and the Cheats button moves like the others. The weapon menu shows the whole list and highlights the selected weapon when **Ignore weapon size** lets you carry more than its four slots hold.

v142 brought the Recomp 2.2 runtime, optional Native Vulkan upscaling and frame generation, the Nightclub dance-floor Easter egg and Invincibility reward, and corrected multiplayer bot head/body randomization with fitted button frames and reliable saving. Existing installations can use **Check for Updates** in the game. If your copy cannot reach the menu, use the installer above.

Supports the original US ISO and **US Rev 1 ISO** as the main game source. Verified Rev 1 discs automatically include their disc DLC, skip the separate DLC page, and cannot use external Title Update 3. Detection checks disc contents rather than box branding. Includes Surface, optional completed-playthrough shaders, corrected player-list highlighting, and clickable OK/Cancel dialogs that restore mouse navigation afterward. See the release's VALIDATION.txt for test coverage and remaining limitations. Native Vulkan uses its own shader cache; the optional completed-playthrough cache seeds Xenos.

---

<div align="center">
  <img src="assets/icon.png" alt="PerfectDarkZeroRecomp" width="480">
</div>

A static recompilation of [**Perfect Dark Zero**](https://en.wikipedia.org/wiki/Perfect_Dark_Zero)
(Xbox 360, 2005, Title ID `4D5307D3`) to native PC, built on the
[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk). The game's PowerPC code
is translated into C++ and compiled. There is no emulator.

A community enhancement of **Perfect Dark Zero**, built on [PerfectDarkZeroRecomp](https://github.com/nikolaygorb/PerfectDarkZeroRecomp).

This project aims to make PDZ feel more fluid, responsive, and comfortable on modern PCs while preserving the original game's concept, missions, atmosphere, and personality. It is especially for fans who missed the pace and freedom of **GoldenEye 007** and **Perfect Dark**, and found PDZ's more deliberate combat closer to hardcore, semi-tactical shooters such as Counter-Strike or the Tom Clancy games.

The enhancement explores that earlier style through optional gameplay rules, improved controls, expanded customization, and new content. Original campaign rules remain available so players can choose how they want to play.

[Download the modded update](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/latest) · [Report a problem](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/issues)

> This is an unofficial fan project, unaffiliated with Microsoft or Rare. You must provide files from your own legally owned copy of Perfect Dark Zero. The update is not a standalone copy of the game.

## Included features and supported content — v143

This inventory describes the shipped TU3 enhancement. Implemented features are not automatically verified on every mission, model or GPU. [Verification checklist and known limitations](VERIFICATION.md) separates those cases. [Exact declared mod options](MOD-OPTIONS.md) records options, defaults and experimental labels from the shipped source.

### Game sources, installation and updates

- Windows 10/11 x64; installer requires .NET Framework 4.8.
- Original US ISO or clean extraction, with Title Update 3 for the current enhancement. Original-disc installation without TU3 uses the earlier build.
- US Rev 1 ISO or extraction converted to the supported TU3 executable; bundled disc maps retained, separate DLC page skipped, external TU3/DLC packages rejected. Detection uses disc contents, not box branding.
- Optional user-supplied DLC for the original disc and additional regional language sources.
- English, French, Latin American Spanish, German, European Spanish, Italian, Japanese, Traditional Chinese and Korean display sources; Japanese voices from the matching source. Chinese/Korean are not separate voice packs.
- Optional Limited Edition bonus DVD PC viewer, with video/audio playback, seeking and keyboard/XInput controls. It does not port the original Xbox menu application.
- Self-contained Setup download, verified staged installation, cancellation rollback, supplied Joanna artwork, comic reader, installer music and independent sound-effect switches.
- Optional **Use the completed playthrough cache (recommended)** or **Build my own cache**. Shared Xenos cache contains shader microcode and D3D12 ROV/RTV/Vulkan pipeline descriptions; Native uses a separate cache.
- In-game update checking, download/redownload, checksum validation, backups and preservation of settings/saves/progress. Updating from v142 and from v140 to v143 is tested offline.
- In-game changelog, public source backup and release checksums.

### Controls, camera and interface

- Keyboard/mouse and controller input; creator-selected keyboard/mouse defaults, configurable bindings, explicit save feedback, duplicate-binding warnings, reset confirmation, middle-button/wheel binding and adjustable editor text.
- Direct mouse look, sensitivity, axis inversion, aim pressure/zoom wheel and configurable walking speed.
- **Field of view tab:** field of view, separate third-person field of view, camera and character settings and view model settings. Double-click a slider to restore its default.
- **First-person body**, on by default: Joanna's own body with one pair of arms, camera-distance and one-handed/two-handed offset sliders. Native cover, third person, rolls, cutscenes, shadows and other cameras keep the native full body.
- **View model:** separate field of view for hands and weapon plus right/up/forward offsets, shown live on the paused screen.
- First-person camera that stays with Joanna's body while she climbs.
- Optional third-person camera, configurable offsets, zoom behavior and first-person gadget transitions.
- First-person breathing/head-roll controls, third-person/cover blinking timing fixes, visible stowed weapons (thigh pistols in first person too) with model-buffer safeguards.
- Automatic forward-push climbing over eligible obstacles up to chest height, with minimum-height and clearance checks.
- Startup intro skipping, cutscene subtitles, mission timer and HUD hiding.
- PD-style extended options: sliding tabs, size/width sliders, consistent text sizing, selectable rows and contextual right-hand help.
- Mouse navigation, wheel selection, click/accept and right-click/back; single-row lobby/Connected Players highlighting; clickable OK/Cancel dialogs with restored input after dismissal.
- Held-movement recovery after brief focus changes, mouse-capture queue corrections and window responsiveness fixes.

### Display and rendering

- Recomp 2.2 integration; Xenos D3D12/Vulkan, experimental D3D11, optional Native Vulkan. **Native Vulkan, its upscaling support and frame-generation controls come from [nikolaygorb / PerfectDarkZeroRecomp](https://github.com/nikolaygorb/PerfectDarkZeroRecomp). Reinstated integrates that upstream work into its TU3 build.**
- Native FSR, XeSS, DLSS and frame-generation controls where supported by hardware; frame generation defaults off.
- Native object motion for the first-person hands and weapon, for upscaling and frame generation. With either on, the renderer reserves up to 320 MB of video memory for motion tracking; `native_scene_object_motion_vertices` lowers it.
- The game's own motion blur uses the hands' and weapon's previous position at their own field of view (no smear while standing still).
- Output resolution choices from 240p to 4K, window/fullscreen controls, aspect-ratio choice, VSync, render-target mode, internal resolution scaling, anti-aliasing and filtering controls.
- Live supported Xenos display changes; Native resolution scale and renderer changes still require restart. Borderless output follows the desktop.
- Background shader compilation or waiting for shaders, graphics presets and shadow-lift control.
- High-frame-rate physics/collision fixes, optional scripted-camera/menu frame cap, D3D12 presentation/VSync correction and Native presentation memory-leak correction.
- Fresh defaults: VSync off, aspect preservation off, scripted-camera cap off, background shader compilation on. Saved choices are retained.

### Campaign rules, cheats and challenges

- Original, Modern and Classic play styles, with style-dependent health/combat behavior and zoomed automatic-fire handling.
- Modern solo full health recovery and checkpoint availability/retention through Dark Agent.
- Manual Reload: empty magazines require Reload, including after pressing Fire.
- Headshots Only: enemy body bullets cause no damage; headshots and explosions retain native damage. This is not a universal instant-kill rule.
- Backpack Reload: unequipped weapons refill using reserve ammunition.
- Invisibility, Invincibility, DK Mode, Alerted Guards, custom mission mode and weapon-only challenge/progression entries with their applicable unlock rules.
- **DK Mode:** every character gets a big head, long arms and a large weapon, with bullet hit areas that grow with them. Unlocked by missing three headshots while aiming at maximum zoom.
- **Intrusive Thoughts Wins Again:** shoot yourself in the leg while the first-person body shows; unlocks Invisibility.
- Custom-mode enemy health, damage, accuracy and reaction controls.
- KSI-74 fired-bayonet recovery and reuse.
- Personal all-weapons/Perfect Agent testing switches exist but are **not enabled for release users** and do not fabricate mission completions.

### Missions, weather and rewards

- Surface custom mission content: terrain, cabin/scenery, boxes, music, Klobb pickup support and red barrels.
- Joanna Short Dress appearance for Nightclub and corresponding character/hand assets.
- Data Core: when the lift leaves the last living scientists behind, one of them shouts after Joanna, in the installed dub language.
- Nightclub added dancers in every play style; added guards in Modern and Classic only (the **Original** play style keeps Mission 1's own enemies, with no added guards and no later spawns from the mod). Distributed placement, concealed forward guard spawning, cancellation of unspent quotas after player progression, wall checks/cleanup for added actors, and reduced additions at seven upstairs-room spawn anchors.
- Stair guards released from fixed-post restrictions after the alarm; slower interior recognition amid fleeing dancers; suppressed muzzle-noise filtering while damage, impacts and witnessed attacks still matter.
- Nightclub unarmed, pre-alarm figure-eight camera sway while stationary or moving. Ten stationary seconds on the dance floor earn **She too surrendered to the music** and unlock Invincibility across difficulties/play styles without enabling it automatically.
- Xbox-style achievement notification with regular/rare artwork and sounds; dance Invincibility reward and original unlock sound at mission completion.
- Custom rain in Missions 1/2, outdoor Mission 1 cinematic rain and AudioScope-only cinematic droplets that clear when its view ends.
- Native snow in Missions 4/6/7 and their applicable cutscenes; enlarged/increased snowfall, lighter Mission 7 density; custom nearby snow supplements Mission 4 only.
- Cold breath, including third-person timing and the marked Mission 7 covered-area/elevator boundaries.
- Sparse native cave drips in Mission 6 under the selected starting-cave ceiling surfaces. Unsafe added splash/ripple emitters are disabled.

### Multiplayer

- Combat Arena and native multiplayer game content from the supplied disc/DLC.
- Expanded character selection, separate head/body customization, Joanna Short Dress and matching first-person hand assets.
- Per-bot random male/female/all heads and bodies, independent part choices and saved settings keyed by stable native configuration slots.
- Randomizer action text fits native button frames and restores after selection feedback; seven customized bots were checked in a live match.
- Multiplayer XP/level progress display on results screens.

### Experimental features and exclusions

- Unrestricted weapon-size inventory experiments and offline AI companion/native-partner experiments are development options, not verified supported game modes.
- Shotgun cosmetic holster copies remain excluded; the playable shotgun is retained.
- No claim of working online matchmaking, cross-platform networking, every model combination, every DLC map or every renderer/GPU configuration is made by this inventory.
- The broader head/body chooser redesign remains unfinished. See the actionable verification list below.

## Installing the modded update

For a first installation, use **PDZ Setup.exe** from the installer ZIP and supply your own supported disc image. For an existing Reinstated installation, use the game's **Check for Updates** option or the runtime update archive. Neither download supplies the original base-game disc.

1. Close the game and back up your installation and saves.
2. Download `PDZ-Reinstated-TU3-Update.zip` from this fork's [Releases](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases).
3. Extract it and copy the contents of its `PDZ-Recomp` folder into your existing modded installation.
4. Start `PDZReinstatedTU3.exe`.

The in-game updater targets this fork's releases and preserves settings, profiles, saves, and base-game files. Existing settings can therefore differ from the defaults supplied for a fresh modded configuration.


## Settings and controls

Configuration is stored in `settings`. Many runtime options are also accessible through **F4**; some changes require restarting the game.

| Setting or control | Purpose |
| --- | --- |
| `settings/hardware.toml` | Rendering, window behavior, gameplay rules, camera, language, and mod options |
| `settings/mapping.toml` | Input configuration and key bindings |
| `Y` / `bind_third_person` | Switch camera views in the modded configuration |
| `pdz_mouse_menu_navigation` | Mouse navigation in supported game menus |
| `pdz_campaign_rules` | `0` = Original, `1` = Modern, `2` = Classic |
| `pdz_shadow_lift` | Adjust dark detail; `0` restores the original shadow treatment |
| `user_language` | Select a language included in your game data |

For example, `user_language = 1` selects English, `3` German, and `4` French. Availability depends on your copy's `pdz/ASSETS/loc/` files. A setting cannot add missing localized audio or text.

## How it runs

PerfectDarkZeroRecomp uses the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) to translate the Xbox 360 game's PowerPC code into C++, which is compiled for PC. The game runs as a native application rather than inside an emulator. ReXGlue's runtime builds on work from Xenia.

## Building the source

**Source availability:** the current enhancement sources, generated TU3 translation, SDK patch, tests, installer sources and packaging tools are backed up under [`reinstated-tu3`](reinstated-tu3). Read its README and BASELINES.json for the matching dependencies and build layout. It is a source backup, not a verified one-command clean-machine build. The root tree below preserves the older upstream build layout.

The Windows build requires **CMake 3.25+**, **Ninja**, and **Clang/LLVM**, along with the required Windows development toolchain. MSVC alone is insufficient. Windows is the tested target; Linux and macOS presets do not imply enhancement support on those platforms.

```sh
git clone --recursive https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated.git
cd Perfect-Dark-Zero-Reinstated
```

For an existing checkout without its SDK submodule:

```sh
git submodule update --init --recursive
```

Extract your own game data with a suitable tool such as [ABGX360](https://github.com/BakasuraRCE/abgx360) or [extract-xiso](https://github.com/XboxDev/extract-xiso/releases). Place it in `assets/`, with the executable at `assets/default.xex`. This directory is excluded from Git.

```sh
cmake --preset win-amd64-release
cmake --build --preset win-amd64-release
```

Code generation runs during the build. The ReXGlue SDK is built from the `thirdparty/rexglue-sdk` submodule.

Run the resulting Windows executable:

```powershell
.\out\build\win-amd64-release\perfectdarkzerorecomp.exe
```

The source build discovers the repository's `assets` directory automatically. Use `--game_data_root` for another location. Build-run logs are written beneath `out/build/<preset>/logs/`.

## Reporting issues

Report enhancement-specific problems in [this fork's issue tracker](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/issues). Include your release version, mission or multiplayer mode, relevant character/head/body choices, and steps to reproduce. Screenshots and logs help; for rendering problems, include your GPU and driver version.

Please distinguish published releases from local test builds. Do not attach game dumps, copyrighted game data, or credentials.

## Credits

- [nikolaygorb / PerfectDarkZeroRecomp](https://github.com/nikolaygorb/PerfectDarkZeroRecomp) — the original recompilation and foundation for this enhancement, including Native Vulkan, upscaling support and frame-generation controls integrated into Reinstated.
- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) and [Xenia](https://github.com/xenia-project/xenia) — recompilation tooling and runtime foundations.
- [n64decomp/perfect_dark](https://github.com/n64decomp/perfect_dark) — the extended menu's colour palette is adapted from it (Copyright 2022 Ryan Dwyer, MIT; the notice is included with the game).
- [uenify / Xbox One Achievement in CSS (Regular and Rare)](https://codepen.io/uenify/pen/KxzKVd) — the in-game Xbox achievement notifications are adapted from this CodePen (Copyright uenify, MIT; the notice is included with the game).
- [xenia-canary/game-patches](https://github.com/xenia-canary/game-patches) — the original 60 FPS and widescreen patches.
- [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) — controller mappings, distributed under its zlib license.
- [ABGX360](https://github.com/BakasuraRCE/abgx360) and [extract-xiso](https://github.com/XboxDev/extract-xiso) — game-data extraction tools.
- Rare and the original Perfect Dark Zero development team — the game this project celebrates.

## License

The project's own code is covered by the [MIT license](LICENSE). Game content remains the property of its respective owners, and third-party components retain their own licenses. The code license does not grant rights to redistribute the game or its assets.

