# Perfect Dark Zero Reinstated

## [Download the latest installer — 2.2 / v142](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller)

**[Download installer ZIP](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/download/PDZInstaller/Perfect.Dark.Zero.Reinstated.v142.zip)** · [Release notes and verification](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller) · [Current TU3 source backup](reinstated-tu3)

v142 brings the Recomp 2.2 runtime, optional Native Vulkan upscaling and frame generation, the Nightclub dance-floor Easter egg and Invincibility reward, and corrected multiplayer bot head/body randomization with fitted button frames and reliable saving. It also includes the recent focus, holstered-weapon, health-recovery, checkpoint and Nightclub fixes. Existing installations can use **Check for Updates** in the game. If your copy cannot reach the menu, use the installer above.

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

## What this project adds

### Gameplay and controls

- **Original, Modern, and Classic campaign rules**, with changes to health recovery and combat behavior in the enhanced modes.
- Enhanced-mode weapon options, including a no-spread setting and automatic fire while zoomed for supported weapons.
- Keyboard and mouse controls, with **mouse menu navigation enabled by default** in the modded distribution.
- Visible stowed/holstered weapons, seen in game's concept arts and renders.
- Physics timing corrections and separate cutscene frame-rate handling. So now cutscenes can be played at a stable speed at frames above 60 FPS, alongside fixed collision detection when the game is played at 120 FPS or higher.

### Combat Arena customization

- Expanded character selection using characters from across the game.
- Reenable **Head Customize** and **Body Customize** choices.
- Individual bot customization through bot options, including random male/female/all head and body choices that preserve the other selected part.
- New outfit for Jo called **Joanna — Short Dress**, and matching first-person hand models for the dress characters.

Head/body combinations are still being refined. Some models need individual adjustments to attachments, textures, or animations.

### Missions and presentation

- Custom missions being add to keep the tradition of additional missions being added when each difficulty is completed.
- A custom Joanna Short Dress appearances for only the Nightclub mission.
- Revised menus, an in-game changelog, and a in game updater.
- Tuned hardware defaults and a mild shadow lift intended to reveal dark details without washing out the whole picture.

## Current release and ongoing work

The current release is [**Reinstated 2.2 / v142**](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller). The release page contains the installer, an in-game update package, checksums, and validation notes.

The underlying recompilation supplies the Windows game runtime, including gameplay, video, audio, saves, and achievements. This enhancement builds on that work.

Shader-cache warmup, compilation scheduling, and temporary texture/pop-in problems are under active investigation. Newer local experiments are **not automatically included in the published release**, and a completely hitch-free first run is not promised.

Extended Options includes optional challenges such as **Manual Reload** and **Headshots Only**, plus cheats including **Backpack Reload**. The dance-floor achievement unlocks Invincibility without enabling it automatically. Character combinations and the broader head/body chooser presentation are still being refined; not every model combination or renderer configuration has been tested.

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

- [nikolaygorb / PerfectDarkZeroRecomp](https://github.com/nikolaygorb/PerfectDarkZeroRecomp) — the original recompilation and foundation for this enhancement.
- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) and [Xenia](https://github.com/xenia-project/xenia) — recompilation tooling and runtime foundations.
- [xenia-canary/game-patches](https://github.com/xenia-canary/game-patches) — the original 60 FPS and widescreen patches.
- [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) — controller mappings, distributed under its zlib license.
- [ABGX360](https://github.com/BakasuraRCE/abgx360) and [extract-xiso](https://github.com/XboxDev/extract-xiso) — game-data extraction tools.
- Rare and the original Perfect Dark Zero development team — the game this project celebrates.

## License

The project's own code is covered by the [MIT license](LICENSE). Game content remains the property of its respective owners, and third-party components retain their own licenses. The code license does not grant rights to redistribute the game or its assets.

