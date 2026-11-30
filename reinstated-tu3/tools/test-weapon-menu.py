"""Weapon menu with more weapons than its four slots hold (Ignore weapon size):
the page follows the selected weapon and the highlight counts on that page.
Builds and runs tests/weapon_menu_test.cpp, then checks the wiring."""
from pathlib import Path
import subprocess

r = Path(__file__).resolve().parent.parent
p = r / 'compatibility-v16/ModdedTU3'
out = p / 'out/tests/weapon-menu'; out.mkdir(parents=True, exist_ok=True)
compiler = r / 'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
obj, exe = out / 'weapon_menu_test.obj', out / 'weapon_menu_test.exe'
subprocess.run([str(compiler), '-std=c++23', '-O1', '-D_DLL', '-D_MT', '-Xclang', '--dependent-lib=msvcrt',
                '-UNDEBUG', '-Wall', '-Wextra', str(p / 'tests/weapon_menu_test.cpp'), '-c', '-o', str(obj)], check=True)
subprocess.run([str(compiler), str(obj), '-fuse-ld=lld-link', '-Xlinker', '/NODEFAULTLIB:libcmt',
                '-Xlinker', '/DEFAULTLIB:msvcrt', '-Xlinker', '/DEFAULTLIB:msvcprt',
                '-Xlinker', '/DEFAULTLIB:ucrt', '-Xlinker', '/DEFAULTLIB:vcruntime', '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)

mouse = (p / 'src/mousehook.cpp').read_text(encoding='utf-8')
patches = (p / 'src/game_patches.cpp').read_text(encoding='utf-8')
def body(text, start):
    part = text[text.index(start):]
    return part[:part.index('\n}')]

# Only the local player's own weapons, and only with the option on.
local = body(mouse, 'bool LocalWeapons(uint32_t player, MenuWeapons& out) {')
assert 'REXCVAR_GET(pdz_ignore_weapon_size)' in local and 'player + 0x142C != local_inventory' in local
# Nothing but the menu policy picks pages any more.
for name in ('inventory_page =', 'previous_count', 'PaginateInventory('):
    assert name not in mouse, name
for fn in ('bool InventoryPageItem(uint32_t ui, uint32_t index, uint32_t& item) {',
           'bool InventoryHighlight(uint32_t player, int& slot) {', 'uint32_t InventorySecondOfPair(uint32_t ui) {',
           'void ChangeInventoryPage(int direction) {', 'int InventoryPage() {', 'int InventoryPages() {'):
    assert 'std::lock_guard lock(weapon_menu_mutex);' in body(mouse, fn), fn

# The highlight: only the weapon menu's own update (sub_824F96A8), not the calls
# that hide the menu in vehicles or build the HUD.
highlight = body(patches, 'REX_HOOK_RAW(sub_823A89E8) {')
assert 'uint32_t(ctx.lr) == 0x824F98E4' in highlight and 'REX_LOAD_U32(ctx.r27.u32 + 76)' in highlight
assert highlight.index('InventoryHighlight(') < highlight.index('__imp__sub_823A89E8(ctx, base);')
icon = body(patches, 'REX_HOOK_RAW(sub_823F5BC0) {')
assert icon.index('__imp__sub_823F5BC0(ctx, base);') < icon.index('InventorySecondOfPair(ui)')
assert '0x82D27CC8 + id * 20 + 12' in icon

# The game code these hooks rely on.
code = {}
for f in (r / 'compatibility-v16/StockTU3/generated/default').glob('pdzstocktu3_recomp.*.cpp'):
    text = f.read_text(encoding='utf-8', errors='replace')
    for fn in ('sub_824F96A8', 'sub_823A69B0', 'sub_823F58F8', 'sub_823F5BC0'):
        at = text.find('DEFINE_REX_FUNC(' + fn + ') {')
        if at >= 0: code[fn] = text[at:text.index('\n}', at)]
assert '// lwz r11,76(r27)' in code['sub_824F96A8'] and 'ctx.lr = 0x824F98E4' in code['sub_824F96A8']
assert '// mr r8,r29' in code['sub_824F96A8']
assert '// lwz r30,96(r11)' in code['sub_823A69B0'] and '// cmplwi cr6,r30,3' in code['sub_823A69B0']
assert '// lbz r11,32(r3)' in code['sub_823F58F8']
assert '// addi r11,r11,31944' in code['sub_823F5BC0'] and '// addi r11,r11,12' in code['sub_823F5BC0']
# The whole list: built and lit before the pages, which stay as the fallback.
assert highlight.index('pdz_weapon_menu::Update(') < highlight.index('InventoryHighlight(') < highlight.index('if (list) ctx.r8.s64 = -1;')
menu = (p / 'src/weapon_menu.cpp').read_text(encoding='utf-8')
assert 'std::recursive_mutex mutex;' in menu and 'LocalMenuPlayer(player)) return false;' in menu
assert 'REX_STORE_U32(object + 28, 1000u);' in menu and 'if (!REX_LOAD_U32(object + 12)) {' in menu
# Scrolling both ways and leaving the Locktopus.
assert 'state[4] |= uint8_t((buttons & kSwitchButton) >> 8);' in mouse
assert mouse.index('if (scroll && detents) {') < mouse.index('pulses.Push(button,button&kSwitchButton?kScrollStart:0)')
for fn in ('824F9A50', '824F8A60', '824F8D38', '8257BA68'):
    assert menu.count(f'REX_HOOK_RAW(sub_{fn}) {{') == 1, fn
wheel = body(menu, 'REX_HOOK_RAW(sub_824F9A50) {')
assert 'LocalMenuPlayer(' in wheel and wheel.index('scrolling = scroll;') < wheel.index('__imp__sub_824F9A50(ctx, base);') < wheel.index('scrolling = 0;')
assert '0x820C7038' in body(menu, 'REX_HOOK_RAW(sub_8257BA68) {')
print('Weapon menu list, pages, highlight and pair icons wired.')
