"""GAME STYLE: Back from the mission screens returns to it, and its changes of
contents happen while the scene and picture panel are faded out."""
from pathlib import Path
r = Path(__file__).resolve().parent.parent
t = (r / 'compatibility-v16/ModdedTU3/src/native_campaign.cpp').read_text(encoding='utf-8')
press = t[t.index('REX_HOOK_RAW(sub_8279CA28) {'):]
press = press[:press.index('\n}\n')]
# Choosing a style leaves the labels in place for the native transitions.
pick = press[press.index('constexpr int rules[]'):press.index('} else if (id == u"MissionMode")')]
assert pick.index('style_away = true') < pick.index('__imp__sub_8279CA28(call, base)') < pick.index('} else Restore(call, base);')
assert pick.count('Restore(call, base)') == 1
# Opening and closing go through a fade; presses meanwhile are swallowed.
assert 'StartStyleFade(StyleFade::Close, scene); consumed = true;' in press
assert 'StartStyleFade(StyleFade::Open, scene);' in press
assert press.index('StyleReturn(call, base)') < press.index('MpPress(call,base,handle,id)')
tick = t[t.index('void Tick(PPCContext& ctx'):t.index('REX_HOOK_RAW(sub_8279CA28) {')]
assert tick.index('StyleFadeTick(') < tick.index('StyleAwayTick(') < tick.index('if (!choosing && !style_away) return;')
assert 'titles[shown] : descriptions[shown]' in tick and 'paths[shown]' in tick and '[selected]' not in tick
away = t[t.index('void StyleAwayTick('):t.index('void StyleOpacity(')]
assert away.index('StyleSceneAlive(call, base)') < away.index('StyleReturn(call, base)')
# The back key is only taken while the style screen itself shows.
assert '(!choosing && style_fade != StyleFade::Open) || key != 0x5801' in t
# The game code relied on: XuiElement opacity is the float at +20.
for f in (r / 'compatibility-v16/StockTU3/generated/default').glob('pdzstocktu3_recomp.*.cpp'):
    s = f.read_text(encoding='utf-8', errors='replace')
    at = s.find('DEFINE_REX_FUNC(sub_82797D20) {')
    if at >= 0:
        assert '// stfs f1,20(r11)' in s[at:s.index('\n}', at)]
        break
else:
    raise SystemExit('XuiElement opacity setter not found')
# The Cheats entry: its own info text, and the authored slide back on losing focus.
cheat = t[t.index('void CheatTick('):t.index('void Restore(')]
assert 'sub_8278DF38' not in cheat  # The game animates it.
gate = t[t.index('REX_HOOK_RAW(sub_823D6B88) {'):]
gate = gate[:gate.index('\n}')]
assert gate.index('call.r3.u32==cheats_entry_handle') < gate.index('ctx.r3.u64=1;return;') < gate.index('__imp__sub_823D6B88(ctx,base);')
assert 'aid_darkxui_frontend_info_leaderboards' in cheat
print('Game style fade and back navigation wired.')
