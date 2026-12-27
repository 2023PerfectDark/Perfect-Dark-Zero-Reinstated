# Perfect Dark Zero Reinstated for RecompLauncher

**Windows x64 · Reinstated v148 · Recomp 2.8**

This is the portable edition for [RecompLauncher](https://recomplauncher.com/game/perfect-dark-zero-reinstated). It uses the same gameplay code as the v148 TU3 build. The regular [standalone installer and in-game update](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller) stay on their own release.

## Get started

1. If the catalog still offers the installer, unpack the [Windows ZIP](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/download/recomplauncher-v148.1/PDZ-Reinstated-RecompLauncher-v148.1-Windows-x64.zip) into a **new, writable folder**. Keep it separate from any existing game or ISO. In RecompLauncher, turn on **Developer tools** under **Settings → Developers**, then use **Add a build** and choose the folder containing `recomplauncher.json`. Local builds are managed manually.
2. In **Easy Setup**, select your US Xbox 360 disc image or the folder with `default.xex`. For an existing Reinstated copy, choose its `assets` folder. Keep the source separate from the destination. Setup creates its own game data and leaves your existing saves and settings where they are.
3. Choose the inputs for your disc below, then run setup. After setup, use **Play** in RecompLauncher. You can disconnect the original disc image. Repeating setup checks the prepared files first. Use a new build folder to change disc versions.

| Your game | Title Update 3 | Map packs |
| --- | --- | --- |
| US Rev 1 | Leave blank | Already included. Leave both blank. |
| Original US disc | Supply your TU3 package, ZIP or extracted update folder | Optional. Choose a package or ZIP for each pack. |
| Prepared Reinstated TU3 or Rev 1 | Leave blank if the original installation is complete | Rev 1 already includes the maps. For original TU3, provide your own packs if needed. |

Setup identifies the disc by its contents. A Platinum Hits or Limited Collector's Edition box alone does not identify a disc revision. Other revisions and the pre-TU3 executable are unsupported here.

## Optional Reinstated files

For the full v148 experience, choose the [v148 download ZIP](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/download/PDZInstaller/Perfect.Dark.Zero.Reinstated.v148.zip), its extracted `PDZ Setup.exe`, or a local v148 install folder under **Reinstated v148 extras**. Setup only reads verified data. It never starts the installer. If you choose an existing v148 installation as your game, it also checks that folder for extras automatically.

These files include extra models, Surface map resources, menu art and fonts, voices, effects, and optional NVIDIA libraries. Without them, features that depend on these files can be missing or unavailable. The portable ZIP contains no disc image, extracted game files, map packs, title update, saves or keys. Use your own legally obtained game files.

## Settings and updates

The launcher exposes output resolution, fullscreen, campaign frame limit, detailed FPS and intro skipping. Use **Extended Options** in the game for the remaining settings. Your profile stays under `user`, configuration under `settings`, logs under `logs`, and launcher-managed shader caches under `recompdata/cache`. Back up `user` and `settings` before moving between editions. The standard edition never needs to be replaced to try this build.

Under RecompLauncher, **Changelogs** replaces **Check for Updates**. The game doesn't check for, download or install updates in that mode. The desktop launcher handles catalog builds. Local builds added through developer tools don't receive automatic updates. Always launch this edition through RecompLauncher.

The Windows setup helper uses .NET Framework 4.8. Linux, Proton and Steam Deck have not been tested. If setup rejects a damaged package, choose a clean copy. If Windows reports a long path, use a shorter local folder.
