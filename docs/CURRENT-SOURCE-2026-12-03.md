# Current source backup — December 3, 2026

The selected local game source, generated TU3 code, installer and packaging
sources, SDK working-tree patch and source additions were exported again and
compared with the existing GitHub backup. They matched the v143 source already
published. The new snapshot metadata records this verification separately from
release validation. Its 1,642 inventory entries passed SHA-256 verification.
No new game build, installation, gameplay test or release upload was performed.

## Latest release evidence

The November 30 publication receipt identifies Reinstated 2.2 / v143, published
under the existing [PDZInstaller release](https://github.com/2023PerfectDark/Perfect-Dark-Zero-Reinstated/releases/tag/PDZInstaller).
Its source publication commit was `9c008efe35f064d70b9c1060ce0d272bccc57f50`;
later README/credit commits remain preserved. The December 3 source refresh
started at `27a52ff`. The latest first-person-body handoff records publication
and supersedes its earlier entries saying v143 was unpublished.

Recorded release hashes:

- Installer ZIP: `cd48a994243a86ceef887cd860f59eb33c54b8e78a955ee9e9df8788790a0c50`.
- In-game update ZIP: `f122bc1e609f02bf6a923411d7ce1a0a4f5b011aa6f45c0ac38cf1c7b429fdfb`.
- Final game EXE: `02ac9ba99537e8c050a78e9daef1e8544486219290d8553e4d1966641429ad7a`.

These are historical receipt/handoff identities, not fresh gameplay results.

## Preserved implementation and owner confirmations

The latest November 28–30 first-person-body handoff records per-view body draw
edits that restore native matrices after drawing, view-model/FOV and native
renderer motion fixes, DK Mode, the full weapon list, gadget screen scaling,
contextual wheel switching, doorway/cover fixes and menu fixes. The owner
confirmed the first-person arm separation, DK Mode visuals and later enlarged
head hit areas, the whole weapon list, Locktopus display and weapon-switch exit,
wheel switching, doorways and firing from cover near walls, game-style fades
and Back navigation, and the final Cheats-button animation. Live view-model
slider preview and the sharp view model at changed FOV were also owner-confirmed
with DLSS and frame generation enabled; the latter was not separately rechecked
with upscaling and frame generation disabled.

The DK Mode head confirmation included live head hits; arms and hands in that
last session relied on the recorded offline checks. This is not a claim that
every outfit, split-screen view, hit region or camera transition was retested.

The scientist handoff records the Data Core lift line playing at the lift-use
press before the enemy alert, confirmed by the owner on November 29. The code
uses the native health getter, an animation-based knockout check, press hooks
and a departure fallback. The earlier native flag checks were replaced after
failed live tests. Seven language clips were included in the v143 packages;
the game recordings themselves are not included in this source backup.

Scientist-line checks still unconfirmed in that handoff: no line with a scientist
aboard, no false trigger elsewhere, no repeated line on a later ride, reset on
restart/retry, fail-closed behavior for invalid data, and non-English playback.
The later release entry supersedes the older note that only English was staged.

## Preservation and scope

The source exporter is deliberately selective. Saves, personal settings, logs,
credentials, original disc inputs, compiled runtimes and build intermediates
are excluded. Existing historical source files are retained. This snapshot is
not a verified clean-machine, one-command build and does not replace local
rollback binaries or the private working handoffs.

Sources reviewed for this summary: `CLAUDE-FIRST-PERSON-BODY.md` (latest entry
November 30, 15:11), `CLAUDE-MISSION0-SCIENTIST-LINE.md` (latest release note
November 29), and the local `v143-published.json` receipt. Private logs and
machine-specific personal paths are intentionally not copied here.
