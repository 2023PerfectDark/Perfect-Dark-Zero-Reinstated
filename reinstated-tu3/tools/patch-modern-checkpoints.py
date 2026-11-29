"""Extend only audited native checkpoint-event gates to Modern campaign rules.

Keep any other patches already present in each generated translation unit.
Stock generated code and all unrelated difficulty checks remain untouched.
"""
from pathlib import Path
import hashlib
import json
import re

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / 'compatibility-v16/ModdedTU3'
STOCK = ROOT / 'compatibility-v16/StockTU3/generated/default'

# unit, script evaluator, native difficulty skip destination, event word/mask,
# highest native checkpoint difficulty (1 Secret Agent, 2 Perfect Agent).
# Each event is independently matched to its native 0x40 checkpoint consumer.
SITES = [
    (119, '823223F0', '823272D4', 28, 0x40000, 1),
    (149, '822DC250', '822E28A4', 20, 0x2000000, 1),
    (183, '82311AB0', '823143C0', 16, 0x800, 1),
    (191, '822C5EB0', '822C61A8', 12, 0x800, 1),
    (20, '82364E40', '82364EE0', 16, 0x10000000, 1),
    (28, '82358C58', '8235BDA4', 20, 0x8000, 1),
    (37, '82347130', '8234B2DC', 12, 0x20000000, 2),
    (72, '82288888', '822899EC', 16, 0x20000, 1),
    (52, '8229F090', '822A1278', 16, 0x8, 1),
    (83, '822AE948', '822B0EBC', 28, 0x10000, 1),
    (90, '823326B0', '823329BC', 20, 0x4000000, 2),
    (153, '82376848', '82378F58', 16, 0x40, 2),
]
DECLARATION = 'bool PdzModernCheckpoints(uint8_t* base);\n'


def patch_text(text, function, destination, event_word, event_mask, native_maximum):
    marker = f'DEFINE_REX_FUNC(sub_{function})'
    assert text.count(marker) == 1, function
    start = text.index(marker)
    end = text.find('DEFINE_REX_FUNC(', start + len(marker))
    if end < 0:
        end = len(text)
    body = text[start:end]
    old = f'if (ctx.cr6.gt) goto loc_{destination};'
    new = f'if (ctx.cr6.gt && !PdzModernCheckpoints(base)) goto loc_{destination};'
    # A shared destination may have unrelated incoming branches. Anchor this
    # change to the exact native checkpoint difficulty comparison.
    prefix = (rf'// cmpwi cr6,r11,{native_maximum}\n\s*'
              rf'ctx\.cr6\.compare<int32_t>\(ctx\.r11\.s32, {native_maximum}, ctx\.xer\);\n\s*'
              rf'// bgt cr6,0x{destination.lower()}\n\s*')
    matches = list(re.finditer(prefix + '(?:' + re.escape(old) + '|' + re.escape(new) + ')', body))
    assert len(matches) == 1, (function, destination, len(matches))
    match = matches[0]
    following = body[match.end():match.end() + 1700]
    assert re.search(rf'ctx\.(r\d+)\.u64 = ctx\.\1\.u64 \| {event_mask};', following), function
    assert re.search(rf'REX_LOAD_U32\(ctx\.r\d+\.u32 \+ {event_word}\)', following), function
    body = body[:match.start()] + match[0].replace(old, new) + body[match.end():]
    return text[:start] + body + text[end:]


def main():
    backup = ROOT / 'staging/pre-modern-checkpoints/generated-patched'
    backup.mkdir(parents=True, exist_ok=True)
    review = []
    for unit, function, destination, word, mask, native_maximum in SITES:
        name = f'pdzstocktu3_recomp.{unit}.cpp'
        target = PROJECT / 'generated-patched' / name
        previous = target.read_text() if target.exists() else (STOCK / name).read_text()
        was_patched = target.exists()
        snapshot = backup / name
        if not snapshot.exists():
            snapshot.write_text(previous)
        updated = patch_text(previous, function, destination, word, mask, native_maximum)
        if DECLARATION not in updated:
            insertion = updated.index('DEFINE_REX_FUNC(')
            updated = updated[:insertion] + DECLARATION + '\n' + updated[insertion:]
        target.write_text(updated)
        review.append({
            'file': name, 'function': function, 'skip_destination': destination,
            'event_word': word, 'event_mask': hex(mask),
            'native_maximum': native_maximum,
            'existing_patched_unit': was_patched,
            'stock_sha256': hashlib.sha256((STOCK / name).read_bytes()).hexdigest(),
            'output_sha256': hashlib.sha256(target.read_bytes()).hexdigest(),
        })
    (PROJECT / 'modern-checkpoints-generated-review.json').write_text(json.dumps(review, indent=2) + '\n')
    print(f'Patched {len(review)} audited checkpoint-only difficulty branches')


if __name__ == '__main__':
    main()
