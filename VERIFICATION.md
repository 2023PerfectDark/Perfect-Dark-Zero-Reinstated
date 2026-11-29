# Known limitations and owner verification checklist — v142

User confirmation is distinct from compilation, automated tests and an agent observing gameplay. An unchecked item is not automatically a known bug.

## Known limitations / unfinished work

- [ ] Wider head/body chooser layout still needs the requested neat native-PDZ redesign; randomizer function/button fit is fixed.
- [ ] Shotgun cosmetic holster copies remain disabled for stability.
- [ ] Added native cave splash/ripple emitters remain disabled because they broke weapon effects.
- [ ] Other users' binding-save failures remain unreproduced. Owner saving works; collect an affected user's install path, version and save error before calling this resolved.
- [ ] Native scale remains startup-only; immediate refresh of already-loaded display-language text is unverified.
- [ ] First-person body can flicker/overlap arms; offline AI companion and native partner are experimental.
- [ ] A clean-machine source build is not yet verified as one command. Non-Windows enhancement support is not established.

## Test in the game — not explicitly confirmed by the owner

1. Fresh Nightclub: pass guard spawn areas, then backtrack. No new guards should appear behind you or visibly ahead; canceled guards must not respawn elsewhere.
2. Check Nightclub walls/corners, stairs, upper floors and parking for embedded added dancers/guards. Finish the mission to catch progression regressions.
3. Trigger the alarm by the three stair guards: all should leave their posts and navigate normally. Check slower recognition amid fleeing dancers.
4. Fight in the identified upstairs room: reduced added guards should ease the push down the stairs. Reload fresh; existing actors do not demonstrate the reduction.
5. Modern Perfect Agent and Dark Agent: reach a checkpoint, die/retry repeatedly, and verify objectives/checkpoint retention. Compare Original/Classic.
6. Backpack Reload: spend ammunition, unequip/re-equip, verify magazine/reserve accounting and saved toggle behavior.
7. Headshots Only: test body hits, headshots, explosives and special enemies. Body bullets should do no damage; allowed attacks keep native damage.
8. Automatic climbing: check the final minimum, low obstacles, chest-high obstacles, ceiling clearance and different missions.
9. Weather: check Mission 1 ending cinematic, snow cutscenes in 4/6/7, Mission 7 marked indoor/elevator boundaries, third-person breath and Mission 6 cave coverage.
10. Surface: repeatedly pick up, reload, switch and drop the Klobb; verify scenery/barrels and mission stability.
11. Multiplayer: restart after customizing bots, remove/re-add bots, change roster order and test split-screen. Check head-only/body-only choices and varied combinations. Seven models were agent-verified; owner approved the menu appearance.
12. Achievement audio: confirm the Xbox-style regular sound is audible; verify rare artwork/sound if triggered. Dance sway and mission-end Invincibility reward/sound are already owner-confirmed.
13. Rev 1: try every bundled DLC map and campaign progression. Owner confirmed one DLC map, not every map.
14. Rendering: FSR/XeSS/DLSS modes and frame generation on supported GPUs, fractional scales, shader-cache choices and extended mission sessions. Native DLSS frame generation reached gameplay in an agent test.
15. Stability: longer sessions with headshots, shotgun switching, gun pickups, death/retry and mission transitions. Owner said shotgun switching seemed fixed; this is not an exhaustive crash guarantee.
16. Focus: extended play with other windows open. Initial owner report was no desktop flashes; longer confirmation remains useful.
17. Frame pacing: repeat the reported 120 Hz, 2x/3x resolution and 8x filtering comparison with VSync on/off. The original reporter's comparison remains open.
18. Change display language and check already-loaded menus; verify immediate refresh separately from loading a new screen.
19. Bonus DVD: test a physical controller, pause-preserving seek and video/audio playback.

## Already confirmed by the owner

KSI-74 bayonet reuse; final Manual Reload and third-person/cover blinking fixes; single-row player-list highlighting; clickable dialogs with restored mouse input; general menu/live-display work; native snow size/density; restored muzzle flash/smoke after disabling cave splashes; AudioScope droplets; Modern full regeneration and suppressed-shot crowd behavior; stationary dance sway; mission-end Invincibility reward/sound. These confirmations apply to the tested behavior, not every later hardware or mission combination.
