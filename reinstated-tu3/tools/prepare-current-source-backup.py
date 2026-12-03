"""Preserve a dated working source snapshot without publishing a game release."""
from pathlib import Path
import hashlib
import json
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
dest = root / 'staging/reinstated-github-backup/reinstated-tu3'
historical_readme = (dest / 'README.md').read_text(encoding='utf-8')
historical_baselines = json.loads((dest / 'BASELINES.json').read_text())
subprocess.run([sys.executable, str(root / 'tools/prepare-source-backup.py'),
                '--installer-version', 'v143', '--game-version', 'v143'], check=True)
# Reuse the reviewed v143 source-only additions. Do not execute its historical
# release metadata, documentation claims, or obsolete-file deletion section.
supplement = root / 'tools/prepare-v143-source-supplement.py'
source = supplement.read_text(encoding='utf-8').split(
    '# Preserve the exact base needed to apply the cumulative SDK patch,', 1)[0]
scope = {'__file__': str(supplement), '__name__': '__source_supplement__'}
exec(compile(source, str(supplement), 'exec'), scope)
metadata = json.loads((dest / 'BASELINES.json').read_text())
metadata['last_release_reference'] = historical_baselines.get(
    'last_release_reference', historical_baselines.get('release'))
metadata['snapshot'] = {
    'date': '2026-12-03',
    'kind': 'working-source-backup',
    'validation': 'Source checksums verified; no new build or gameplay validation.',
    'release_assets_changed': False,
}
(dest / 'BASELINES.json').write_text(json.dumps(metadata, indent=2) + '\n')
prefix = '''# Reinstated TU3 working-source backup — December 3, 2026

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

'''
if '## Prior release documentation (historical)\n\n' in historical_readme:
    historical_readme = historical_readme.split('## Prior release documentation (historical)\n\n', 1)[1]
(dest / 'README.md').write_text(prefix + historical_readme, encoding='utf-8')
inventory = scope['inventory']
for name in ('BASELINES.json', 'README.md', 'compatibility-v16/libmspack-working-tree.patch'):
    path = dest / name
    if path.exists():
        inventory[name] = hashlib.sha256(path.read_bytes()).hexdigest()
(dest / 'SOURCE-SHA256.json').write_text(json.dumps(inventory, indent=2) + '\n')
for name, expected in inventory.items():
    assert hashlib.sha256((dest / name).read_bytes()).hexdigest() == expected, name
print(json.dumps({'snapshot_date': '2026-12-03', 'verified_files': len(inventory)}))
