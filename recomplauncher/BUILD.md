# Build the launcher edition

This tag adds the launcher integration to the public project history. The older `reinstated-tu3` directory is a dated source backup. It does not contain the full v148 build tree. Use the matching Reinstated v148 TU3 working tree and its pinned Recomp 2.8 runtime for this patch. Do not apply it to the stock recomp or the historical backup.

1. From the matching TU3 directory, check and apply `recomplauncher/launcher.patch` with `git apply --check` and `git apply` using its full path. Rebuild the Windows x64 Release target `PDZReinstatedTU3.exe`. This changes the updater, its navigation and the legacy runtime repair path only when the process sees `RECOMPLAUNCHER=1`.
2. Use Python 3.11 or later, jsonschema and .NET Framework 4.8 on Windows. From the root of this tag, run the following with the verified v148 build inputs. Use fresh output directories.

```powershell
python recomplauncher/build-helper.py X:/v148/installer/tools X:/out/helper
python recomplauncher/package.py X:/v148/installer X:/out/PDZReinstatedTU3.exe X:/out/helper X:/out/schema.json X:/out
```

Use the [official schema](https://recomplauncher.com/schema/recomplauncher.json) for the local schema file. The packager reads the reviewed v148 payload manifest, checks the allowed runtime files and verifies every compressed file. Only program files, the revision adapter, notices, changelog, instructions and the manifest go in the ZIP. Never package a played game folder.

The headless helper accepts `--game=`, `--update=`, `--dlc1=`, `--dlc2=` and `--extras=`. Each path is part of a single argument. The two indexes record filenames and sizes. The update manifest records file identities. The optional extras list pins the mod edition. None of these manifests contains the game data. The optional v148 package is read as a fixed, verified archive. Nothing from it is launched during setup.

## Repeat the checks

- Validate the manifest and make sure the ZIP starts at the program directory. Test both supported discs in separate fresh folders and require the correct TU3 for original US.
- Reject an external update or map pack on Rev 1. Test invalid inputs and a repeat without sources. Existing saves, options and the original game should remain untouched.
- Start with the manifest arguments and the launcher environment. Verify the game can read settings and writes its cache under the launcher data folder. Confirm the changelog works and that updater operations do nothing in managed mode.
- For the standalone regression check, include the complete v148 runtime, unset the launcher variables and start without extra arguments.

The launcher setup uses a separate headless program because the existing host starts the graphics runtime. It never writes an updated game executable. The managed host remains the same program between launches.
