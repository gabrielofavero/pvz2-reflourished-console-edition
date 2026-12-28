---
name: find-jit-translations
description: Pull Xbox Device Portal JIT translation logs for PvZ2 Reflourished, turn new guest destinations into permanent AOT coverage, and remember verified entries across runs.
---

# Find JIT translations

Work from the repository root. Read [Xbox translation triage](../xbox-translation-triage/SKILL.md) for evidence, guest identity, and how to fix coverage. Follow `AGENTS.md` for builds, silent verification, deployment, and scratch cleanup.

## Collect Xbox evidence before rebuilding

1. Create a fresh capture directory under `out/find-jit-translations/`. Run
   `./scripts/extract-logs-xbox.ps1 -OutDir $capture`, passing the configured
   console target and Device Portal authentication when needed. Record the
   installed package version. The extractor lists the package's remote
   `LocalState` and downloads `jit-translations.log`, `host.log`, and
   `host-report.json` when present. Use this run's files only.
2. Group complete `pc=` records by the image and native DLL SHA-256 pair on
   their `jit-v1` header. Read `host.log` for the current JIT state, dispatch
   misses, and failed translations. A missing or header-only translation log
   yields no published PCs. Diagnose host-log failures using the triage skill
   and report an unreachable console or failed download as a blocker.
3. For each section with new records, recover its exact local guest artifacts.
   Start with `<configured-work-root>/dev-xbox-guest/aot-identity.json` and
   check retained guest builds for older sections. Run
   `python tools/xbox_jit.py <matching-guest-dir> <findings.json> --log <jit-translations.log>`
   for each matching identity. Archive the validated findings before a rebuild
   can replace the guest. Reuse saved findings only for the same header pair
   and PCs already validated against it. A new PC under an old header still
   needs its matching guest. Report unmatched sections and keep them pending.

## Skip completed entries and fix new gaps

- Use `git rev-parse --path-format=absolute --git-path find-jit-translations`
  as the local state directory. Keep normalized collector reports under
  `evidence/<image-sha256>-<native-sha256>.json` and completed coverage in
  `verified.json`. Keep raw logs and temporary build evidence in `out/`.
  Load state before reviewing findings. See [state and verification](references/state.md)
  for the identity, skip, and write rules.
- Deduplicate findings by library name, library SHA-256, and hexadecimal
  ELF offset. Map candidates to the current guest by the same library hash
  and offset. Check current AOT dispatch coverage in batches. Entries already
  verified for the current guest can skip review and rebuild. Covered entries
  without a ledger receipt can be verified and recorded as already covered.
- Investigate each remaining mapped entry and its caller. Fix a recognizable
  destination pattern in `tools/elf-image.py`. Add narrow, reviewed pinned
  offsets to `xbox/aot/startup-coverage-1.5.0.json` under the exact input
  library SHA-256 when appropriate. Use `tools/aot_audit.py review` for
  provisional `-Hints` experiments. Persist the fix through the normal build
  before marking it complete. A changed library hash needs its own evidence.

## Verify and report

For coverage changes, dot-source `dev.ps1` and use `build-xbox-aot` with the
configured inputs and console target. Verify candidate PCs explicitly against
the rebuilt DLL and replay affected routes with JIT disabled when practical.
The dev command installs the signed package on Xbox and checks its installed
identity and version. Record verified AOT entries even if deployment or replay
is blocked, and report those outcomes separately. With zero changes needed,
avoid rebuilding or deploying.

Report the console package version, counts for previously completed, already
covered, newly implemented, and pending entries, and the verification, replay,
and deployment outcomes that apply. Keep unmatched or failed evidence pending.
