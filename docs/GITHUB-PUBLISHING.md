# GitHub backup and publishing procedure

Reviewed December 3, 2026. Adapted from the local November 29 publishing runbook,
with the November 30 v143 publication records. Historical versioned scripts are
references; inspect their fixed paths, versions and cleanup behavior before use.

## Source backup

1. Read the current handoffs and repository status. Preserve other contributors'
   edits and all local rollback copies. The publication checkout is
   `staging/reinstated-github-backup`; the public branch is `main`.
2. Fetch the remote and reconcile upstream edits without force pushing.
3. Review `tools/prepare-source-backup.py` and the applicable source supplement.
   Export selected source, generated code, the cumulative SDK patch, tests,
   installer sources, build inputs and attributed resources. Exclude personal
   data, credentials, discs and compiled runtimes. Do not label current untested
   edits as a released version. The December 3 wrapper is date-specific.
4. Verify `SOURCE-SHA256.json`, review `BASELINES.json`, staged filenames, sizes
   and the actual diff. The SDK patch must retain its correct Git base; record
   the merged upstream integration revision separately.
5. Preserve README download links and owner confirmations. Clearly distinguish
   source verification, automated checks and gameplay confirmations.
6. Commit the reviewed source/docs and push normally to `main`. If rejected,
   fetch and reconcile; never force overwrite upstream. Check the remote commit
   matches the intended result. Record the commit and limits in the handoff.

## Release assets are a separate operation

A source commit does not update the installer or in-game updater. A release
requires separately reviewed build, packaging, validation and publication.
Never run a historical publisher just to perform a source backup.

For a deliberately requested new release:

1. Identify the actual current release and host/runtime hashes, choose a new
   version, and adapt its preparation, finalization and publication scripts.
2. Stage the matching EXE, renderer/runtime DLLs, vendor notices, updater assets
   and reviewed mod assets. Preserve compatibility copies for old updater
   allowlists and update the runtime bridge's pinned hashes when DLLs change.
3. Validate payload hashes, ZIP integrity, installer paths, cancellation and
   rollback, original-disc/TU3 and Rev 1 behavior, optional caches, and an
   isolated clean install. Test actual old-helper migration and bridge loading.
   Record gameplay checks separately; a successful build is not a visual test.
4. Retain verified old assets and metadata. Upload replacements to temporary
   names, verify every digest/size/state, then promote them transactionally.
   Preserve the prior release on failure. Remove superseded assets only after
   verified replacements exist and publication scope authorizes it.
5. Confirm release metadata, Latest status, final download links and digests;
   push corresponding source/docs only when their release links are available.
   Verify public updater checks in isolated fixtures without altering the live
   game profile. Preserve receipts and rollback information.

Use configured Git credentials internally; never write tokens into files,
command arguments, output or documentation. Keep the game running unless a
requested installation actually requires replacing locked files. Preserve
settings, saves, achievements and unlocks throughout.

## Current historical reference

v143 was published November 30, 2026. See
[the December 3 status record](CURRENT-SOURCE-2026-12-03.md) for source and asset
identities. v142 commands in the older runbook are superseded release examples,
not current publish instructions. No release assets were changed during this
December 3 source-backup task.
