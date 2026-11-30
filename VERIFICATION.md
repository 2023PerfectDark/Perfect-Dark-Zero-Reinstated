# Known limitations and owner verification checklist — v143

User confirmation is distinct from compilation, automated tests and an agent observing gameplay. An unchecked item is not automatically a known bug.

## Known limitations / unfinished work

- [ ] Wider head/body chooser layout still needs the requested neat native-PDZ redesign; randomizer function/button fit is fixed.
- [ ] Shotgun cosmetic holster copies remain disabled for stability.
- [ ] Added native cave splash/ripple emitters remain disabled because they broke weapon effects.
- [ ] Other users' binding-save failures remain unreproduced. Owner saving works; collect an affected user's install path, version and save error before calling this resolved.
- [ ] Native scale remains startup-only; immediate refresh of already-loaded display-language text is unverified.
- [ ] First-person body: confirmed with one pair of arms; not every stance, outfit, weapon and field of view has been checked. Offline AI companion and native partner are experimental.
- [ ] The paused view model preview moves the hands and weapon only; lights, muzzle flash and culling bounds follow at the next game update.
- [ ] With an upscaler or frame generation on, the native renderer reserves up to 320 MB of video memory for motion tracking. Low-memory GPUs have not been tested.
- [ ] A clean-machine source build is not yet verified as one command. Non-Windows enhancement support is not established.

## Test in the game — not explicitly confirmed by the owner

### New in v143

- [ ] Nightclub in the **Original** play style: finish the mission, backtracking along the way. Check Classic as well.
- [ ] DK Mode: shots at the enlarged arms and hands, other missions and characters, multiplayer bots, switching it on and off in a mission, and cutscenes.
- [ ] Self-shot: Invisibility stays unlocked after a restart.
- [ ] Climbing: different obstacles and heights, with and without the upscaler.
- [ ] Data Thief and other gadget screens at a changed view model field of view (Locktopus confirmed).
- [ ] Wheel scrolling beside a weapon on the ground and with paired weapons; switching out of the Locktopus with a controller.
- [ ] Doors in the other missions, including double doors and locked doors.
- [ ] Menus with an online profile signed in; returning to the menu after a mission.
- [ ] Weapon menu with Ignore weapon size: pairs of pistols, more than six weapons, dropping weapons, and the Dark Ops buy menu.
- [ ] First-person body: crouching, rolling and cover transitions, different outfits (including the Short Dress) and weapon types, thigh pistols, low and high field of view.
- [ ] View model: far offsets and other field of view values on other renderers (Xenos D3D12/Vulkan), and the smear fix with the upscaler and frame generation both off.
- [ ] Data Core: the scientists' shout in the other dub languages; no shout with a scientist aboard or on later rides, and again after a restart.
- [ ] The same motion-tracking changes with FSR, XeSS, other GPUs and low video memory.

### Carried over

1. Fresh Nightclub (Modern/Classic): pass guard spawn areas, then backtrack. No new guards should appear behind you or visibly ahead; canceled guards must not respawn elsewhere.
2. Check Nightclub walls/corners, stairs, upper floors and parking for embedded added dancers/guards. Finish the mission to catch progression regressions.
3. Trigger the alarm by the three stair guards: all should leave their posts and navigate normally. Check slower recognition amid fleeing dancers.
4. Fight in the identified upstairs room: reduced added guards should ease the push down the stairs. Reload fresh; existing actors do not demonstrate the reduction.
5. Third-person cold breath: explicit confirmation of this view remains separate from the confirmed weather/cutscene boundaries.
6. Multiplayer: restart after customizing bots, remove/re-add bots, change roster order and test split-screen. Check head-only/body-only choices and varied combinations. Seven models were agent-verified; owner approved the menu appearance.
7. Rare achievement variant: artwork and sound still need an explicit check. The regular Xbox-style achievement sound, dance sway and mission-end reward/sound are owner-confirmed.
8. Rev 1: try every bundled DLC map and campaign progression. Owner confirmed one DLC map, not every map.
9. Rendering: FSR/XeSS/DLSS modes and frame generation on supported GPUs, fractional scales, shader-cache choices and extended mission sessions. Native DLSS frame generation reached gameplay in an agent test.
10. Stability: longer sessions with headshots, shotgun switching, gun pickups, death/retry and mission transitions. Owner said shotgun switching seemed fixed; this is not an exhaustive crash guarantee.
11. Focus: extended play with other windows open. Initial owner report was no desktop flashes; longer confirmation remains useful.
12. Frame pacing: repeat the reported 120 Hz, 2x/3x resolution and 8x filtering comparison with VSync on/off. The original reporter's comparison remains open.
13. Change display language and check already-loaded menus; verify immediate refresh separately from loading a new screen.
14. Bonus DVD: test a physical controller, pause-preserving seek and video/audio playback.


## Already confirmed by the owner

### Additional owner confirmations — November 29 and 30, 2026 (v143)

- First-person body: one pair of arms in first person.
- DK Mode: big heads, long arms and large weapons, and the unlock by missing three headshots at maximum zoom. Bullets hit the enlarged head (the session's log shows hits that the normal-size head would have missed).
- Data Core: the scientist's shout (English) when the lift leaves them behind.
- Hands and weapon sharp at a changed view model field of view, with DLSS and DLSS frame generation on (RTX 4090).
- View model sliders move the hands and weapon live on the paused screen.
- Weapon menu with more weapons than its four slots (Ignore weapon size): shows the whole list and highlights the selected weapon (the session's log shows lists of three to five weapons).
- Locktopus screen at a changed view model field of view (the session's log shows it drawn at the gadget's scale).
- Mouse wheel scrolling through weapons both ways, and leaving the Locktopus by switching weapons.
- Doorways while doors open, and firing from cover after the weapon was raised near a wall.
- Game Style fades and Back from Mission Mode, and the Cheats button moving like the others.
- After playing the release candidate: everything else working. Its open checks were Nightclub in the Original play style, shooting one's own leg and the climbing camera; session logs show Nightclub without the mod's added enemies in Original and with them in Modern, and an own-leg hit.

These confirm the reported checks on the owner's PC; they do not cover every weapon, outfit, renderer or GPU.

### Additional owner confirmations — November 28, 2026

- Modern checkpoint retention after repeated deaths on Perfect Agent/Dark Agent.
- Backpack Reload and Headshots Only working in the owner's tests.
- Final automatic-climbing minimum and overhead clearance.
- Weather/cutscene boundaries.
- Repeated Klobb pickup, switching and reloading.
- Xbox-style achievement sound. Mission-end unlock sound was already confirmed.

These confirm the reported checks; they do not establish every special-enemy case, renderer, mission combination, third-person breath view or rare achievement variant.

KSI-74 bayonet reuse; final Manual Reload and third-person/cover blinking fixes; single-row player-list highlighting; clickable dialogs with restored mouse input; general menu/live-display work; native snow size/density; restored muzzle flash/smoke after disabling cave splashes; AudioScope droplets; Modern full regeneration and suppressed-shot crowd behavior; stationary dance sway; mission-end Invincibility reward/sound. These confirmations apply to the tested behavior, not every later hardware or mission combination.
