"""Build offline EXE resources from the original CodePen achievement assets.

The existing RGBA art was rasterized from uenify's linked SVGs and 147-frame
spritesheet. PNG compression changes neither its pixels nor atlas layout.
MP3s are decoded once during preparation; runtime uses SDL PCM playback.
"""
from pathlib import Path
import hashlib
import json
import struct
import subprocess
import wave
from PIL import Image

root = Path(__file__).resolve().parents[1]
project = root / 'compatibility-v16/ModdedTU3'
source = project / 'settings'
dest = project / 'resources/achievement'
dest.mkdir(parents=True, exist_ok=True)
ffmpeg = root / 'staging/iphone-audio-tools/imageio_ffmpeg/binaries/ffmpeg-win-x86_64-v9.0.2.exe'
assert ffmpeg.is_file(), 'Provide the pinned local FFmpeg decoder before preparing resources'

urls = {
    'xbox': 'https://dl.dropboxusercontent.com/s/uopiulb5yeo1twm/xbox.svg?dl=0',
    'trophy': 'https://dl.dropboxusercontent.com/s/k0n14tzcl4q61le/trophy_full.svg',
    'trophy-no-handles': 'https://dl.dropboxusercontent.com/s/cd4k1h6w1c8an9j/trophy_no_handles.svg',
    'gamerscore': 'https://dl.dropboxusercontent.com/s/gdqf5amvjkx9rfb/G.svg?dl=0',
    'rare': 'https://dl.dropboxusercontent.com/s/ocn6nk0102mtiwq/spritesheet.png',
    'regular-sound': 'https://dl.dropboxusercontent.com/s/8qvrpd69ua7wio8/XboxAchievement.mp3',
    'rare-sound': 'https://dl.dropboxusercontent.com/s/po1udpov43am81i/XboxOneRareAchievement.mp3',
}
manifest = {'reference': 'https://codepen.io/uenify/pen/KxzKVd',
            'author': 'uenify', 'code_license': 'MIT', 'assets': []}
for name in ('xbox', 'trophy', 'trophy-no-handles', 'gamerscore', 'rare'):
    path = source / 'achievement-art' / (name + '.rgba')
    data = path.read_bytes()
    width, height = struct.unpack('<II', data[:8])
    assert len(data) == 8 + width * height * 4
    image = Image.frombytes('RGBA', (width, height), data[8:])
    output = dest / (name + '.png')
    image.save(output, optimize=True)
    assert Image.open(output).convert('RGBA').tobytes() == data[8:]
    manifest['assets'].append({'name': output.name, 'source': urls[name],
                              'sha256': hashlib.sha256(output.read_bytes()).hexdigest(),
                              'rgba_sha256': hashlib.sha256(data[8:]).hexdigest(),
                              'width': width, 'height': height})
for name in ('regular', 'rare'):
    path = source / ('achievement-' + name + '.mp3')
    output = dest / (name + '.wav')
    subprocess.run([str(ffmpeg), '-nostdin', '-v', 'error', '-y', '-i', str(path),
                    '-map_metadata', '-1', '-c:a', 'pcm_s16le', str(output)], check=True)
    with wave.open(str(output), 'rb') as wav:
        assert wav.getcomptype() == 'NONE' and wav.getsampwidth() == 2
        duration = wav.getnframes() / wav.getframerate()
        assert duration > .1
    manifest['assets'].append({'name': output.name, 'source': urls[name + '-sound'],
                              'source_mp3_sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
                              'sha256': hashlib.sha256(output.read_bytes()).hexdigest(),
                              'duration_seconds': duration})
(dest / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
print(json.dumps(manifest, indent=2))
