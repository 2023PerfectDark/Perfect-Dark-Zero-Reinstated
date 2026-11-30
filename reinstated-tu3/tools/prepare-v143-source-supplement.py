"""Supplement the established source export with new non-code build inputs.

Run only after tools/prepare-source-backup.py --installer-version v143
--game-version v143. This changes the local backup checkout, never GitHub.
"""
from pathlib import Path
import hashlib,json,shutil,subprocess

root=Path(__file__).resolve().parent.parent
dest=root/'staging/reinstated-github-backup/reinstated-tu3'
inventory_path=dest/'SOURCE-SHA256.json'
inventory=json.loads(inventory_path.read_text())
assert (dest/'release/SHA256SUMS-v143.txt').is_file()

def copy(path):
    relative=path.relative_to(root)
    target=dest/relative
    target.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(path,target)
    inventory[relative.as_posix()]=hashlib.sha256(path.read_bytes()).hexdigest()

copy(Path(__file__).resolve())

# Embedded UI artwork/audio is from the attributed CodePen, not disc assets.
resources=root/'compatibility-v16/ModdedTU3/resources/achievement'
expected={'gamerscore.png','LICENSE.txt','manifest.json','rare.png','rare.wav',
          'regular.wav','trophy-no-handles.png','trophy.png','xbox.png'}
assert {p.name for p in resources.iterdir() if p.is_file()}==expected
for path in sorted(resources.iterdir()):copy(path)

# The PD menu's MIT notice (new in the v143 packages; src/pd_menu_*.h refers to it).
copy(root/'compatibility-v16/ModdedTU3/mod_assets/licenses/perfect-dark-menu-MIT.txt')

# Keep vendor attribution alongside the packaging sources, without binaries.
notices=root/'installer/payload/tu3/mod_assets/licenses/recomp-2.2'
expected_notices={'DLSS-LICENSE.txt','FSR-LICENSE.md','XeSS-LICENSE.txt',
                  'XeSS-third-party-programs.txt'}
assert {p.name for p in notices.iterdir() if p.is_file()}==expected_notices
for path in sorted(notices.iterdir()):copy(path)

sdk=root/'compatibility-v16/sdk'
extra_suffixes={'.inc','.inja','.glsl','.glsli','.hlsl','.hlsli','.slang','.s'}
for name in subprocess.check_output(['git','-C',str(sdk),'ls-files','--others','--exclude-standard','-z']).decode().split('\0'):
    if not name:continue
    path=sdk/name
    if path.suffix.lower() in extra_suffixes or path.name=='LICENSE.ArmyOfTwoRecompilation':copy(path)

# Preserve the exact base needed to apply the cumulative SDK patch, and record
# the reviewed upstream integration separately from that older Git baseline.
metadata_path=dest/'BASELINES.json'
metadata=json.loads(metadata_path.read_text())
metadata['release']={'reinstated':'2.2','installer':'v143','date':'2026-11-30',
                     'upstream_game_release':'https://github.com/nikolaygorb/PerfectDarkZeroRecomp/releases/tag/2.2',
                     'merged_sdk_revision':'0e59f9332a59b0fcfb72446db8d56518c349c2fe'}
metadata_path.write_text(json.dumps(metadata,indent=2)+'\n')

# The exporter never deletes. These two were replaced by mission0_scientist.* and
# are no longer in the mod's source (Git history and older trees keep them).
for name in ('mission0_dialogue.h','mission0_dialogue.inl'):
    relative='compatibility-v16/ModdedTU3/src/'+name
    assert not (root/relative).exists() and relative not in inventory,relative
    (dest/relative).unlink(missing_ok=True)

readme=dest/'README.md'
text=readme.read_text(encoding='utf-8')
text=text.split('\n## v143 validation and build inputs',1)[0].rstrip()+'\n'
text+='''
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
'''
readme.write_text(text,encoding='utf-8')
inventory_path.write_text(json.dumps(inventory,indent=2)+'\n')
print(json.dumps({'files':len(inventory),'supplemented_resources':len(expected),
                  'snapshot':str(dest)},indent=2))
