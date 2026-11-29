"""Supplement the established source export with new non-code build inputs.

Run only after tools/prepare-source-backup.py --installer-version v142
--game-version v142. This changes the local backup checkout, never GitHub.
"""
from pathlib import Path
import hashlib,json,shutil,subprocess

root=Path(__file__).resolve().parent.parent
dest=root/'staging/reinstated-github-backup/reinstated-tu3'
inventory_path=dest/'SOURCE-SHA256.json'
inventory=json.loads(inventory_path.read_text())
assert (dest/'release/SHA256SUMS-v142.txt').is_file()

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
metadata['release']={'reinstated':'2.2','installer':'v142','date':'2026-11-28',
                     'upstream_game_release':'https://github.com/nikolaygorb/PerfectDarkZeroRecomp/releases/tag/2.2',
                     'merged_sdk_revision':'0e59f9332a59b0fcfb72446db8d56518c349c2fe'}
metadata_path.write_text(json.dumps(metadata,indent=2)+'\n')

readme=dest/'README.md'
text=readme.read_text(encoding='utf-8')
text=text.split('\n## v142 validation and build inputs',1)[0].rstrip()+'\n'
text+='''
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
'''
readme.write_text(text,encoding='utf-8')
inventory_path.write_text(json.dumps(inventory,indent=2)+'\n')
print(json.dumps({'files':len(inventory),'supplemented_resources':len(expected),
                  'snapshot':str(dest)},indent=2))
