"""Doorways drawn every frame although doors update at 30 Hz, and the raised
weapon near walls released when cover or a cutscene ends its updates."""
from pathlib import Path
r = Path(__file__).resolve().parent.parent
src = r / 'compatibility-v16/ModdedTU3/src'
door = (src / 'game_patches.cpp').read_text(encoding='utf-8')
hook = door[door.index('REX_HOOK_RAW(sub_82561240)'):]
hook = hook[:hook.index('\n}')]
assert hook.index('1.0/30.0') < hook.index('RefreshDoor(ctx,base,door);') < hook.rindex('__imp__sub_82561240(ctx,base);')
wall = (src / 'weapon_wall_raise.inl').read_text(encoding='utf-8')
update = wall[wall.index('bool UpdateWallRaise('):]
update = update[:update.index('\n}\n')]
# Every way out of the camera/player checks releases the pose.
gate = update[update.index('const auto mode='):update.index('const auto first=')]
assert 'REX_LOAD_U8(mode+11)>1' in gate and 'if(!Readable(session,1)||!REX_LOAD_U8(session))ReleaseWallRaise(ctx,base,action);' in gate
assert update.count('ReleaseWallRaise(ctx,base,') == 4
release = wall[wall.index('void ReleaseWallRaise(PPCContext call'):]
release = release[:release.index('\n}')]
assert release.index('REX_STORE_U8(action+47,native);') < release.index('REX_STORE_U32(action+4,1)') < release.index('sub_8223B0D0(call,base);')
# The game code relied on: the last steps of the door update.
for f in (r / 'compatibility-v16/StockTU3/generated/default').glob('pdzstocktu3_recomp.*.cpp'):
    t = f.read_text(encoding='utf-8', errors='replace')
    at = t.find('DEFINE_REX_FUNC(sub_82561240) {')
    if at >= 0:
        body = t[at:t.index('\n}', at)]
        for op in ('// lwz r29,1084(r31)', '// stbx r9,r11,r10', '// lwz r4,1088(r31)', '// bl 0x82656ca8', '// bl 0x82562af0'):
            assert op in body, op
        break
else:
    raise SystemExit('door update not found')
print('Doorways and the raised weapon wired.')
