# Perfect Dark Zero Reinstated

<a href="https://recomplauncher.com/game/perfect-dark-zero-reinstated"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

**[Download the RecompLauncher edition for Windows x64](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/recomplauncher-v148.1)** · [Easy Setup](RecompLauncher.md) · [Build notes](recomplauncher/BUILD.md)

This tag adds portable launcher support to v148. Use RecompLauncher for this edition. The installer and in-game update instructions below apply to standalone installations.

## [Download the latest installer — 2.8 / v148](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller)

**[Download installer ZIP](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/download/PDZInstaller/Perfect.Dark.Zero.Reinstated.v148.zip)** · [Release notes and verification](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller) · [SHA-256 checksums](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/download/PDZInstaller/SHA256SUMS-v148.txt) · [TU3 source archive](reinstated-tu3)

> **Already have Reinstated TU3?** Open **Check for Updates → Download update** on the main menu, then restart when prompted. The in-game update preserves your settings, key bindings, saves and progress.

**New in v147** · Reinstated now uses [nikolaygorb’s PerfectDarkZeroRecomp 2.8](https://github.com/nikolaygorb/PerfectDarkZeroRecomp/releases/tag/2.8), with CPU and GPU optimizations, longer light draw distances and improved handling of left and right keyboard modifiers.

**Compare graphics** · Pause a mission, then go to **Extended Options → Graphics → Compare graphics**. After changing a supported setting, press **C** or controller **Y**. Drag the divider or use **Left** and **Right** to compare the same view. Choose **Use before** or **Keep after**, then select **Save settings**.

<details>
<summary>Previous updates</summary>

**v146** · Switch **Game aspect** in **Extended Options → Display** while playing. Choosing **16:9** now restores the original camera view after switching to ultrawide. Select **Save settings** to keep the choice for your next launch.

v145 updated Reinstated to [PerfectDarkZeroRecomp 2.7](https://github.com/nikolaygorb/PerfectDarkZeroRecomp/releases/tag/2.7). It updated movie audio and retained Reinstated’s cutscene timing fixes. It also added campaign uses for the Jackal EMP Marker, improved mouse aiming and expanded character variants and damage effects.

v144 added **Options → Movies** with 35 cutscenes, Play All and Credits. It updated the runtime to Recomp 2.6, improved cutscene motion and added campaign FPS presets, ultrawide options and Data Core ammo regeneration for Weapon Only challenges.

v143 added Joanna's **first-person body**, a **Field of view tab** with live **view model** settings, the **DK Mode** cheat, the **Intrusive Thoughts Wins Again** achievement with its Invisibility unlock, the Data Core scientists' shout and a first-person camera that follows Joanna while climbing. It fixes the smear of the hands and weapon at a changed view model field of view. In Nightclub, the **Original play style** no longer gets the mod's added enemies or later spawns. Gadget screens (the Locktopus' rings and lights) stay on the gadget at any view model field of view. The mouse wheel scrolls through weapons both ways while switching, and switching weapons puts the Locktopus away. The room behind an opening door no longer flickers to sky, and going into cover with the weapon raised near a wall no longer stops you from firing. Back from Mission Mode returns to Game Style, which fades like the other screens, and the Cheats button moves like the others. The weapon menu shows the whole list and highlights the selected weapon when **Ignore weapon size** lets you carry more than its four slots hold.

v142 brought the Recomp 2.2 runtime, optional Native Vulkan upscaling and frame generation, the Nightclub dance-floor Easter egg and Invincibility reward, and corrected multiplayer bot head/body randomization with fitted button frames and reliable saving.

</details>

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

## Included features and supported content — v147

For the tested configurations and limitations, see the [v147 release notes](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller) and the installer’s **VALIDATION.txt**. The [verification checklist](VERIFICATION.md) and [declared mod options](MOD-OPTIONS.md) cover the earlier v143 build.

### Game sources, installation and updates

- Windows 10/11 x64; installer requires .NET Framework 4.8.
- Original US ISO or clean extraction, with Title Update 3 for the current enhancement. Original-disc installation without TU3 uses the earlier build.
- US Rev 1 ISO or extraction converted to the supported TU3 executable; bundled disc maps retained, separate DLC page skipped, external TU3/DLC packages rejected. Detection uses disc contents, not box branding.
- Optional user-supplied DLC for the original disc and additional regional language sources.
- English, French, Latin American Spanish, German, European Spanish, Italian, Japanese, Traditional Chinese and Korean display sources; Japanese voices from the matching source. Chinese/Korean are not separate voice packs.
- Optional Limited Edition bonus DVD PC viewer, with video/audio playback, seeking and keyboard/XInput controls. It does not port the original Xbox menu application.
- Self-contained Setup download, verified staged installation, cancellation rollback, supplied Joanna artwork, comic reader, installer music and independent sound-effect switches.
- Optional **Use the completed playthrough cache (recommended)** or **Build my own cache**. The optional cache includes shared Xenos shader microcode. Recomp 2.8 builds compatible pipelines locally. Native Vulkan uses a separate cache.
- The in-game updater checks for updates, verifies checksums and backs up files before installation. Offline upgrades to v145 passed with the v140, v143 and v144 update helpers. Isolated upgrades from v145 to v146 and from v146 to v147 also passed.
- In-game changelog and release checksums.

### Controls, camera and interface

- Keyboard/mouse and controller input; creator-selected keyboard/mouse defaults, configurable bindings, explicit save feedback, duplicate-binding warnings, reset confirmation, middle-button/wheel binding and adjustable editor text.
- Jetpack aiming uses the same mouse sensitivity, zoom scaling and inversion as the stationary M60 turret. Mouse movement steers RPG Wire Fire.
- **All weapon aim poses** adjusts the alignment of sights and visibility through optics, including the M60 rear aperture.
- Direct mouse look, sensitivity, axis inversion, aim pressure/zoom wheel and configurable walking speed.
- **Field of view tab:** field of view, separate third-person field of view, camera and character settings and view model settings. Double-click a slider to restore its default.
- **First-person body**, on by default: Joanna's own body with one pair of arms, camera-distance and one-handed/two-handed offset sliders. Native cover, third person, rolls, cutscenes, shadows and other cameras keep the native full body.
- **View model:** separate field of view for hands and weapon plus right/up/forward offsets, shown live on the paused screen.
- First-person camera that stays with Joanna's body while she climbs.
- Optional third-person camera, configurable offsets, zoom behavior and first-person gadget transitions.
- First-person breathing/head-roll controls, third-person/cover blinking timing fixes, visible stowed weapons (thigh pistols in first person too) with model-buffer safeguards.
- Automatic forward-push climbing over eligible obstacles up to chest height, with minimum-height and clearance checks.
- Startup intro skipping, cutscene subtitles, mission timer and HUD hiding.
- **Options → Movies** includes **All Cutscenes**, **Play All** and **Credits**. A or left-click advances one scene. B or right-click returns to the previous scene. Start or Escape exits playback. Credits returns to Movies.
- Controller navigation in the PD overlay, updated window focus handling, co-op mouse input and confirmation dialog handling.
- PD-style extended options: sliding tabs, size/width sliders, consistent text sizing, selectable rows and contextual right-hand help.
- Mouse navigation, wheel selection, click/accept and right-click/back; single-row lobby/Connected Players highlighting; clickable OK/Cancel dialogs with restored input after dismissal.
- Held-movement recovery after brief focus changes, mouse-capture queue corrections and window responsiveness fixes.

### Display and rendering

- Recomp 2.8 supports Xenos D3D12, Xenos Vulkan, experimental Xenos D3D11 and optional Native Vulkan. **Native Vulkan, its upscaling support and frame-generation controls come from [nikolaygorb / PerfectDarkZeroRecomp](https://github.com/nikolaygorb/PerfectDarkZeroRecomp). Reinstated integrates that upstream work into its TU3 build.**
- Native FSR, XeSS, DLSS and frame-generation controls where supported by hardware; frame generation defaults off.
- Native object motion for the first-person hands and weapon, for upscaling and frame generation. With either on, the renderer reserves up to 320 MB of video memory for motion tracking; `native_scene_object_motion_vertices` lowers it.
- The game's own motion blur uses the hands' and weapon's previous position at their own field of view (no smear while standing still).
- Output resolution choices from 240p to 4K, window/fullscreen controls, aspect-ratio choice, VSync, render-target mode, internal resolution scaling, anti-aliasing and filtering controls.
- **Game aspect** switches immediately between 16:9, Match screen, 21:9 and 32:9. Match screen follows the window between 16:9 and 32:9. The HUD, mouse and weather effects follow the picture. Selecting a ratio enables **Preserve aspect ratio**. Turn it off to stretch the image.
- Use the resolution-scale slider and separate switches for motion blur and depth of field.
- Live supported Xenos display changes; Native resolution scale and renderer changes still require restart. Borderless output follows the desktop.
- **Far lighting** and **Light distance** default to Auto. Discrete GPUs use far lighting at 2× distance. Integrated GPUs use the original distance with far lighting off. Manual distance choices are Original, 1.5×, 2× and 4×.
- **Compare graphics** supports texture filtering, far lighting and light distance. Native Vulkan adds temporal upscaling and upscaler mode comparisons. Xenos adds native 2× anti-aliasing comparisons.
- Background shader compilation or waiting for shaders, graphics presets and shadow-lift control.
- Frame pacing for solo gameplay and scripted cameras. Choose 30, 60, 100, 120, 144 or 240 FPS, Adaptive 120/60 or Unrestricted. GPU wait supports Spin, Yield, Sleep and Pause. **F10** toggles the counter for real frames, generated frames, frame time and game-loop tick rate.
- High-frame-rate physics and collision fixes, D3D12 VSync and presentation improvements, Native memory leak fix and deferred Vulkan cache saves during movies.
- New installations start with VSync and aspect preservation off and background shader compilation on. Updates retain saved choices.

### Campaign rules, cheats and challenges

- Original, Modern and Classic play styles, with style-dependent health/combat behavior and zoomed automatic-fire handling.
- **Jackal EMP Marker** toggles with secondary fire. Turn off **Toggle Jackal EMP Marker** under **Gameplay → Weapons** for hold-to-use. In campaign, the red laser tags enemies without a timer and can disable security cameras and automatic turrets for five seconds. Switching the marker on or off plays the RCP target finder sound.
- Eligible generic dataDyne guards have a 50% chance of a female variant and eligible Carrington agents have a 1% chance. The variants use matching combat voices. Scripted speakers keep their original roles when no matching dialogue exists.
- Campaign damage effects include multiple arm and leg hit locations, textured cut surfaces and breakable helmets on supported models. First-person leg hits can leave blood marks while keeping the view clear. **Blood decal limit** controls how many marks remain, from 10 to 160. New marks replace the oldest first.
- Modern solo full health recovery and checkpoint availability/retention through Dark Agent.
- Manual Reload: empty magazines require Reload, including after pressing Fire.
- Headshots Only: enemy body bullets cause no damage; headshots and explosions retain native damage. This is not a universal instant-kill rule.
- Backpack Reload: unequipped weapons refill using reserve ammunition.
- Invisibility, Invincibility, DK Mode, Alerted Guards, custom mission mode and weapon-only challenge/progression entries with their applicable unlock rules.
- Weapon Only challenges start with 800 rounds in reserve and use Data Core's ammo regeneration.
- AI fixes for dodging, cover, corners, grenades and voice cues, plus corrections to zoomed auto-aim, nearby effects, camera and sentry motors.
- **DK Mode:** every character gets a big head, long arms and a large weapon, with bullet hit areas that grow with them. Unlocked by missing three headshots while aiming at maximum zoom.
- **Intrusive Thoughts Wins Again:** shoot yourself in the leg while the first-person body shows; unlocks Invisibility.
- Custom-mode enemy health, damage, accuracy and reaction controls.
- KSI-74 fired-bayonet recovery and reuse.
- Personal all-weapons/Perfect Agent testing switches exist but are **not enabled for release users** and do not fabricate mission completions.

### Missions, weather and rewards

- Surface custom mission content: terrain, cabin/scenery, boxes, music, Klobb pickup support and red barrels.
- Joanna Short Dress appearance for Nightclub and corresponding character/hand assets.
- Data Core: when the lift leaves the last living scientists behind, one of them shouts after Joanna, in the installed dub language.
- The Data Core interlude adds a spiderbot detonation and sound behind the wall. Movie timing updates cover camera and character movement, scene transitions, texture preloading and the Nightclub speedboat and dock sequence.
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

Open **Options → Extended Options** in the main menu or the pause menu. Change tabs with the side arrows, **LB/RB** or **Page Up/Page Down**, and choose **Save settings** to keep your changes. Options that need a restart say so in their description. Double-click a slider that has a default to restore it.

### Keyboard and mouse

These are the defaults of a new installation. An update keeps your own bindings.

| Key | Action |
| --- | --- |
| `W` `A` `S` `D` | Move |
| `Shift` (hold) | Walk; the speed is adjustable |
| Mouse | Look |
| Left mouse | Fire (right trigger) |
| Right mouse | Aim |
| Right mouse + wheel | Adjust the aim zoom |
| `R` | Reload (X) |
| `E` | Interact (A) |
| Wheel down | Switch weapon (Y); while the weapon menu shows, the wheel scrolls both ways |
| Wheel up | B button |
| `Space` / middle mouse | RB / LB |
| `Q` | Left trigger |
| `I` | Inspect the weapon; also bound to the left trigger |
| `Control` / `K` | Left stick press / right stick press |
| Arrow keys | D-pad and right stick |
| `Tab` or `Z` / `Escape` | Back / Start |
| `V` | Toggle the third-person camera |

To change them, use **Extended Options → Controls → Mouse and keyboard bindings**. `Delete` clears a binding, and the editor warns about duplicates. Controllers are detected automatically and work alongside the keyboard and mouse.

In the game's menus, left-click selects, right-click goes back, middle-click sends Start and the wheel moves through the options.

| Function key | Opens |
| --- | --- |
| `F4` | All settings, including renderer options |
| `F6` | Mouse, field of view and gameplay settings |
| `F7` | Achievements |
| `F8` | Mouse menu navigation on/off |
| `F9` | Local player profiles |
| `F3` / `` ` `` | Debug overlay / console |

### Extended Options

| Tab | Options |
| --- | --- |
| Controls | Direct mouse look, sensitivity, axis inversion, walking speed, mouse menu navigation, key bindings, aim trigger pressure |
| Graphics | Renderer, render target mode, shader compilation, quality preset, shadow lift, far lighting, light distance, graphics comparison, texture filtering, anti-aliasing, resolution scale, motion blur, depth of field, simple upscaler and sharpening. Native Vulkan adds temporal upscaling and frame generation where supported |
| Gameplay | Voice and display language, intro skipping, mission timer, cutscene subtitles, weapon aim poses, Jackal EMP Marker toggle, automatic fire while zoomed, sniper headshot gore, its lifetime and blood decal limit |
| Cheats | Invisibility, Invincibility and DK Mode once unlocked; backpack reload, training ammo refill, ignore weapon size |
| Achievements | Unlocked and locked achievements with their requirements |
| Interface | Hide HUD, menu size and width |
| Display | Display mode, monitor, output resolution, VSync, game aspect, aspect preservation, campaign FPS preset, GPU wait, detailed FPS counter |
| Field of view | First-person, third-person and view model field of view; first-person body and its offsets, visible holstered weapons, third-person camera, breathing sway/head roll, view model position |

The play style (**Original**, **Modern** or **Classic**) is chosen on the **Game Style** screen.

### Settings files

Saved in the game's `settings` folder. Close the game before editing them by hand.

| File | Contents |
| --- | --- |
| `settings/hardware.toml` | Rendering, display, gameplay, camera, language and other mod options |
| `settings/keybindings.toml` | Keyboard and mouse bindings, including `bind_third_person` |
| `settings/mapping.toml` | Optional, not created by the installer; `keybindings.toml` takes priority |

| Setting in `hardware.toml` | Default | Purpose |
| --- | --- | --- |
| `pdz_fov` | `58` | First-person field of view, `40`–`120` |
| `pdz_tp_fov` | `0` | Third-person field of view, `40`–`120`; `0` follows `pdz_fov` |
| `pdz_vm_fov` | `0` | Field of view of the hands and weapon, `40`–`120`; `0` follows the main field of view |
| `pdz_vm_offset_x` / `_y` / `_z` | `0` | Hands and weapon position in centimetres: right / up / forward, `-15`–`15` |
| `pdz_first_person_body` | `true` | Show Joanna's body in first person |
| `pdz_tp_zoom_mode` | `2` | Third person while zoomed: `0` stay behind, `1` first person, `2` slide forward |
| `pdz_mouse_sensitivity` | `1.0` | Mouse look sensitivity, `0.05`–`10` |
| `pdz_mouse_menu_navigation` | `true` | Mouse navigation in supported game menus |
| `pdz_walk_speed` | `20` | Walking speed, in percent |
| `pdz_campaign_rules` | `0` | `0` = Original, `1` = Modern, `2` = Classic |
| `pdz_shadow_lift` | | Adjust dark detail; `0` restores the original shadow treatment |
| `native_scene_object_motion_vertices` | | Native Vulkan: lower it to reduce the video memory reserved for motion tracking |
| `user_language` | Chosen in Setup | Text: `1` English, `2` Japanese, `3` German, `4` French, `5` Spanish (Europe), `6` Italian, `7` Korean, `8` Chinese, `10` Spanish (Latin America) |
| `pdz_dub_language` | Chosen in Setup | Voices: `0` English, `1` German, `2` Japanese, `3` Spanish (Latin America), `4` Spanish (Europe), `5` French, `6` Italian |

Languages depend on your copy's `assets/pdz/ASSETS/loc/` files. A setting cannot add missing localized audio or text. See [MOD-OPTIONS.md](MOD-OPTIONS.md) for the v143 settings reference.

## How it runs

PerfectDarkZeroRecomp uses the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) to translate the Xbox 360 game's PowerPC code into C++, which is compiled for PC. The game runs as a native application rather than inside an emulator. ReXGlue's runtime builds on work from Xenia.

## Building the source

The [December 3 source backup](reinstated-tu3) covers v143. See its README and BASELINES.json for the matching dependencies and build layout. The root tree below preserves the older upstream build layout.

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
- [n64decomp/perfect_dark](https://github.com/n64decomp/perfect_dark) — the extended menu's colour palette it's adapted from.
- [uenify / Xbox One Achievement in CSS (Regular and Rare)](https://codepen.io/uenify/pen/KxzKVd) — the in-game Xbox achievement notifications.
- [xenia-canary/game-patches](https://github.com/xenia-canary/game-patches) — the original 60 FPS and widescreen patches.
- [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) — controller mappings, distributed under its zlib license.
- [ABGX360](https://github.com/BakasuraRCE/abgx360) and [extract-xiso](https://github.com/XboxDev/extract-xiso) — game-data extraction tools.
- Rare and the original Perfect Dark Zero development team — the game this project celebrates.

## License

The project's own code is covered by the [MIT license](LICENSE). Game content remains the property of its respective owners, and third-party components retain their own licenses. The code license does not grant rights to redistribute the game or its assets.

