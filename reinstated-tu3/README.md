# Reinstated TU3 working-source backup — December 3, 2026

This is a dated backup of the current selected local source files. The refreshed
game and SDK source selection matched the existing v143 backup. Release
downloads and their checksums remain unchanged. No build or gameplay test was
performed for this backup. The validation statements below describe the prior
v143 release only. This snapshot is not a new tested release.

The exporter preserves existing historical files rather than deleting them.
SOURCE-SHA256.json describes the current exported selection; files outside that
inventory may be retained historical material. Original game inputs, compiled
runtime binaries, personal settings, saves, logs and credentials are excluded.

## Prior release documentation (historical)

# Reinstated TU3 source backup — v143 installer / v143 game

This snapshot preserves the current TU3 modifications, generated TU3 translation,
tests, installer sources, packaging tools, and the SDK working-tree patch.
It sits alongside the older repository tree so that older work is preserved.
`BASELINES.json` identifies the SDK and game baseline commits. Apply
`compatibility-v16/sdk-working-tree.patch` to that SDK baseline; the separately
included SDK files are additions. A libmspack patch is included for its recorded baseline.

The release assets contain the installer and runtime update. The installer embeds
the reviewed playthrough shader seed as an optional choice. Personal saves,
profiles, live settings, crash dumps, and logs are excluded from this snapshot.
Original game disc inputs, compilers, and compiled build intermediates are not included.

The build scripts preserve the working Windows layout and local paths. A clean
machine needs the matching SDK dependencies, LLVM 20.1.8, Visual Studio tools,
Windows SDK, and legally supplied game/TU3 inputs; regenerate the baseline CMake
build and stock objects before running `tools/build-modded-tu3.py --next`.
This is a source backup, not a verified one-command clean-machine build.

`installer/VALIDATION.txt` records test coverage and outstanding gameplay checks.
The installer accepts the original US disc and US Rev 1. Rev 1 compatibility
uses verified source/output images; tools/make-rev1-compatibility-patch.py
documents patch generation from locally supplied inputs.

## v143 validation and build inputs

This snapshot includes the first-person body, the Field of view tab and view model
settings with their live preview and motion fixes, the climbing camera, DK Mode,
the Intrusive Thoughts Wins Again achievement, the Data Core scientist lines, the
Original play style in Nightclub, the weapon menu with the whole weapon list and
wheel scrolling, gadget screens that follow the view model
field of view, the doorway, cover and menu fixes and the native renderer's first-person object motion
(`compatibility-v16/sdk/src/graphics/native`). The installer and runtime update include matching
runtime libraries; the game EXE checks the shipped renderer's SHA-256 at startup
(`src/runtime_update_bridge.cpp`), so the two are built and shipped together.
The upstream integration revision is recorded separately in BASELINES.json;
apply the cumulative SDK patch to the recorded SDK Git base.

The embedded achievement icons and sounds, conversion manifest and attribution
are under `compatibility-v16/ModdedTU3/resources/achievement`. The PD menu's MIT
notice is under `compatibility-v16/ModdedTU3/mod_assets/licenses`. Native shader
sources, code-generation templates and assembly tests omitted by older exports
are included. Vendor runtime SDK downloads remain pinned by the exported CMake
modules; their redistributable binaries are not source files. The packaged vendor
notices are preserved under
`installer/payload/tu3/mod_assets/licenses/recomp-2.2`. The Data Core scientist
clips are the game's own recordings; they are packaged with the release and are
not part of this source snapshot.

`installer/VALIDATION.txt` lists what the owner confirmed in game for v143, the
automated checks and what has not been checked in game.

From v142: bot randomization was checked against seven customized bot models in a
live 15-bot Subway match, with Player 1 unchanged, and the owner approved the
updated menu's appearance. All six randomizer functions and persistence
migrations have targeted tests. A complete restart, split-screen and every
possible head/body combination were not individually checked in the game. The
wider character chooser redesign is still separate work.

The source inventory covers files copied for this release. Older release tools
and documentation remain in the snapshot for history and are not instructions
to run against the current release without reviewing their versioned inputs.
