# Reinstated TU3 source backup — v142 installer / v142 game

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

## v142 validation and build inputs

This snapshot includes the Recomp 2.2 integration, Native Vulkan upscaler/frame
generation support, the Nightclub dance reward and current multiplayer bot
customization correction. The installer and runtime update include matching
runtime libraries. The upstream integration revision is recorded separately in
BASELINES.json; apply the cumulative SDK patch to the recorded SDK Git base.

The embedded achievement icons and sounds, conversion manifest and attribution
are under `compatibility-v16/ModdedTU3/resources/achievement`. Additional native
shader sources, code-generation templates and assembly tests omitted by older
exports are now included. Vendor runtime SDK downloads remain pinned by the
exported CMake modules; their redistributable binaries are not source files.
The packaged vendor notices are preserved under
`installer/payload/tu3/mod_assets/licenses/recomp-2.2`.

Bot randomization was checked against seven customized bot models in a live
15-bot Subway match, with Player 1 unchanged. The user approved the updated
menu's appearance.
All six randomizer functions and persistence migrations have targeted tests.
A complete restart, split-screen and every possible head/body combination were
not individually checked in the game. The wider character chooser redesign is
still separate work; this release fixes randomizer application and button fit.

The source inventory covers files copied for this release. Older release tools
and documentation remain in the snapshot for history and are not instructions
to run against the current release without reviewing their versioned inputs.
