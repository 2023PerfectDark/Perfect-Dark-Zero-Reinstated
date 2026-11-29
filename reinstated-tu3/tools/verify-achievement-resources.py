"""Validate EXE resource bytes without starting the game or loading its DLLs."""
from pathlib import Path
import ctypes
from ctypes import wintypes
import hashlib
import sys

root = Path(__file__).resolve().parents[1]
binary = Path(sys.argv[1]).resolve()
assets = root / 'compatibility-v16/ModdedTU3/resources/achievement'
names = ['xbox.png', 'trophy.png', 'trophy-no-handles.png', 'gamerscore.png',
         'rare.png', 'regular.wav', 'rare.wav', 'LICENSE.txt']
kernel = ctypes.WinDLL('kernel32', use_last_error=True)
kernel.LoadLibraryExW.argtypes = [wintypes.LPCWSTR, wintypes.HANDLE, wintypes.DWORD]
kernel.LoadLibraryExW.restype = wintypes.HMODULE
kernel.FindResourceW.argtypes = [wintypes.HMODULE, ctypes.c_void_p, ctypes.c_void_p]
kernel.FindResourceW.restype = wintypes.HRSRC
kernel.LoadResource.argtypes = [wintypes.HMODULE, wintypes.HRSRC]
kernel.LoadResource.restype = wintypes.HGLOBAL
kernel.LockResource.argtypes = [wintypes.HGLOBAL]
kernel.LockResource.restype = ctypes.c_void_p
kernel.SizeofResource.argtypes = [wintypes.HMODULE, wintypes.HRSRC]
kernel.SizeofResource.restype = wintypes.DWORD
kernel.FreeLibrary.argtypes = [wintypes.HMODULE]
kernel.FreeLibrary.restype = wintypes.BOOL
module = kernel.LoadLibraryExW(str(binary), None, 0x02 | 0x20)  # DATAFILE | IMAGE_RESOURCE
if not module:
    raise ctypes.WinError(ctypes.get_last_error())
try:
    for resource_id, name in enumerate(names, 4201):
        resource = kernel.FindResourceW(module, resource_id, 10)
        assert resource, f'Missing RCDATA {resource_id}: {name}'
        loaded = kernel.LoadResource(module, resource)
        address = kernel.LockResource(loaded)
        size = kernel.SizeofResource(module, resource)
        assert address and size, f'Empty resource: {name}'
        data = ctypes.string_at(address, size)
        expected = (assets / name).read_bytes()
        assert data == expected, f'Embedded resource differs: {name}'
        print(resource_id, name, len(data), hashlib.sha256(data).hexdigest())
finally:
    kernel.FreeLibrary(module)
print('All eight embedded achievement resources match source assets.')
