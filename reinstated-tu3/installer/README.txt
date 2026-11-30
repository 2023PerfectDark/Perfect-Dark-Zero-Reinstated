Perfect Dark Zero Reinstated 2.2 - v143
November 30, 2026

GET STARTED
Extract the download ZIP and open PDZ Setup.exe. Its support files are embedded.
Requires 64-bit Windows 10/11 and .NET Framework 4.8. Choose a new destination
folder. Installation is staged and verified before that folder is published.
Existing installations are not overwritten by Setup.

Supply your original US or US Rev 1 Perfect Dark Zero Xbox 360 ISO, or a clean
extraction. The installer checks the executable and disc contents; box labels
such as Platinum Hits or Limited Collector's Edition do not determine support.
Other base-disc revisions are not supported.

Rev 1: the installer automatically prepares the supported TU3-compatible build
and retains the bundled maps. It skips separate DLC installation and rejects
external Title Update 3. It does not run the Rev 1 executable directly.
Original US disc: supply Title Update 3 to install the current Reinstated build.
An original content package or ZIP is accepted. Without TU3, Setup installs the
earlier original-disc build, which does not contain the latest features.
Optional DLC and language sources must be supplied by you. Setup never downloads
game discs, title updates, DLC or voices and never modifies the source ISO.

Launch PDZReinstatedTU3.exe after installation (perfectdarkzerorecomp.exe for the
earlier original-disc build). No CMD launcher is needed. Settings and saves
remain in the installed game folder.

EXISTING PLAYERS
Use Check for Updates in the game. The v143 update includes matching 2.2 runtime
files and a compatibility path for older updater versions. Settings, saves,
key bindings and earned progress are preserved. Do not mix DLLs from different
recomp releases. If reinstalling, keep your existing game folder as a backup.

NEW IN THIS RELEASE
- First-person body, on by default: Joanna's own body is visible in first person,
  with one pair of arms. Extended Options > Field of view > Camera and character
  has its camera distance and one-handed/two-handed offsets, thigh-holstered
  pistols, and the off switch. Native cover, third person, rolls, cutscenes,
  shadows and other cameras keep the native full body.
- Field of view tab: field of view, third-person field of view, camera and
  character settings, and view model settings together. Double-click a slider
  to return it to its default. The first-person camera stays with Joanna's body
  while she climbs over obstacles.
- View model: hands and weapon have their own field of view and right/up/forward
  offsets, updated live on the paused screen. Fixed: at a changed view model
  field of view the game's own motion blur smeared the hands and weapon outward
  from the screen centre, even standing still. The native renderer tracks their
  motion for upscaling and frame generation. Gadget screens (the Locktopus'
  rings and lights) stay on the gadget.
- DK Mode cheat: big heads, long arms and large weapons for every character, with
  bullet hit areas that grow with them. Unlock it by missing three headshots
  while aiming at maximum zoom.
- Achievement "Intrusive Thoughts Wins Again": shoot yourself in the leg while
  the first-person body shows, and unlock Invisibility.
- Data Core: the last scientists shout after Joanna when the lift leaves them
  behind, in the installed dub language.
- Nightclub (Mission 1), Original play style: no added enemies and no later
  spawns from the mod. The dancing crowd keeps its own count. Modern and Classic
  keep their added guards.
- Weapon menu: with Ignore weapon size on (Cheats), the menu shows the whole
  list while you scroll and highlights the weapon you switch to, also past its
  four slots. Before, it stayed on the last weapon picked up.
- Mouse wheel: bound to the weapon switch, it scrolls through your weapons both
  ways while you are switching, without running its other binding. Switching
  weapons also puts the Locktopus away.
- Fixed: the room behind an opening door flickering to sky, and not being able to
  fire after going into cover with the weapon raised near a wall.
- Menus: Back from Mission Mode returns to Game Style, which now fades like the
  other screens. The Cheats button moves and lights up like the others.
- With an upscaler or frame generation on, the native renderer reserves up to
  320 MB of video memory for motion tracking; native_scene_object_motion_vertices
  in settings/hardware.toml lowers it.
Full release history is available under Check for Updates > Changelogs.

GRAPHICS AND SHADERS
Extended Options > Graphics offers Xenos and Native Vulkan. Native Vulkan is
optional and still needs wider hardware/mission testing. FSR, XeSS, DLSS and
frame generation depend on the renderer and GPU. Changing renderer requires a
restart; use the menu's instructions for other options. Native has its own cache.
The installer offers:
  Use the completed playthrough cache (recommended)
  Build my own cache
The completed cache contains shareable Xenos shader microcode and D3D12 ROV/RTV
and Vulkan pipeline descriptions. Your GPU still prepares these shaders; a
first launch may take longer, and new effects/settings can need compilation.
It is for the TU3 build. Native builds a separate cache as you play.
Build my own cache omits the seed. No creator saves, personal settings, map logs
or driver-specific shader binaries are included with either choice.

CONTROLS AND PROGRESSION
Extended Options includes graphics, input and gameplay controls. The key editor
saves custom bindings; duplicate bindings warn before confirmation. Delete
clears a binding. Escape offers Bind or Cancel. Middle mouse and wheel actions
are bindable; wheel input while aiming is reserved for zoom. Missions, weapons
and difficulties follow normal progression; development unlocks are not enabled
for fresh installations. Headshots only, Manual Reload and Backpack reload
remain available in their relevant Challenges/Cheats menus.

LANGUAGES
Installer text: English, Japanese, German, French, European Spanish, Italian,
Korean, Traditional Chinese and Latin American Spanish.
Optional game language sources:
  US (En,Fr,Es): English, French and Latin American Spanish.
  Europe (En,Fr,De): German.
  Europe (En,Es,It): European Spanish and Italian.
  Japan/Korea (En,Ja,Zh,Ko): Japanese, Traditional Chinese, Korean text;
    Japanese voices. Chinese/Korean are display options, not voice options.
Install matching sources before choosing languages. Reload the mission after
changing voices. The separate Limited Edition bonus DVD remains optional.

BONUS DVD AND INSTALLER GALLERY
The PC bonus viewer preserves disc files and plays video/audio with bundled VLC.
Launch PDZ Bonus DVD.exe. Up/Down selects, Enter plays, M returns, Space pauses,
Esc returns/exits, Left/Right seeks ten seconds, and Home/End jumps to start/end.
XInput: D-pad selects/seeks, A plays, B returns, Start pauses. Physical-controller
verification remains pending. The seek controls preserve pause state.
Installer music and SFX have separate switches. Click the comic gallery to
pause/read; Fit Page, 100%, +/-, Ctrl+wheel and scrolling control the view.

CREDITS AND LICENCES
PerfectDarkZeroRecomp: https://github.com/nikolaygorb/PerfectDarkZeroRecomp
extract-xiso: https://github.com/XboxDev/extract-xiso
extract-xiso's licence is embedded in tools/LICENSE.TXT. Native renderer vendor
notices are installed under mod_assets/licenses/recomp-2.2/. The achievement
notification attribution is in mod_assets/licenses/achievement-CodePen-MIT.txt.
VLC 3.0.24 components/licences are installed under bonus/vlc/ when selected.
VLC archive: https://download.videolan.org/pub/videolan/vlc/3.0.24/
No full game disc is bundled. See VALIDATION.txt for test scope and limitations.
