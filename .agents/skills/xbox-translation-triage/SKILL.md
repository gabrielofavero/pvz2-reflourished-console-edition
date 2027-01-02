---
name: xbox-translation-triage
description: Investigate guest dispatch misses in PvZ2 Reflourished on Xbox, review jit-translations.log and host.log, fill AOT coverage gaps, and fix reproducible Xbox JIT translation failures.
---

# Xbox translation triage

Work from the repository root. Follow `AGENTS.md` for scratch cleanup, silent
tests, Xbox builds, and deployment.

## Collect and identify the evidence

1. Run `scripts/extract-logs-xbox.ps1` before rebuilding or replacing the
   matching guest artifacts. Note the installed version and keep the downloaded
   `jit-translations.log`, `host.log`, and `host-report.json`. Use the versioned
   log directory or a distinct `-OutDir` when retaining multiple captures.
2. Check `jit-translations.log` for `pc=` records in a matching `jit-v1` section.
   A header alone provides no translated PCs. It may persist across installs.
   Confirm the session's JIT state in `host.log` and check for dispatch misses
   or failed translations even when the translation log has no records.
3. For any recorded PCs, run
   `python tools/xbox_jit.py <matching-guest-dir> <findings.json> --log <jit-translations.log>`.
   Use the guest directory containing the exact image and native DLL identified
   by the log hashes. If those artifacts are missing, report the mismatch and
   recover them before importing those records. A `pc=` record means the JIT
   published a block. It does not verify that the game completed the route.

## Fix and verify

- Map each miss to the exact guest library and offset, then check whether the
  current AOT guest already covers it. Inspect the branch or callback that
  reaches it. Fix the scanner in `tools/elf-image.py` when the destination
  follows a recognizable pattern. For a pinned binary, use reviewed,
  hash-bound coverage entries and include the other verified destinations from
  the same table when applicable. Use `tools/aot_audit.py review` for reviewed
  build hints. `scripts/build-guest.ps1 -Hints` accepts that format. Durable
  pinned offsets used by normal builds belong in
  `xbox/aot/startup-coverage-1.5.0.json` under the matching input library hash.
- For an unsupported instruction or incorrect translation, reproduce the
  failure in `tools/test-xbox-jit.cpp` with the AOT entry absent. Use the host
  log's entry PC, failing PC, instruction word, and reason when available.
  Improve `xbox/host/guest_jit.cpp` and verify the guest-visible result and any
  affected flags, memory, or control flow against AOT or documented instruction
  semantics. Investigate allocation, executable memory, or cache failures using
  the reported error and runtime state.
- Verify the new entries with `tools/verify-aot-coverage.py` and replay the
  affected route with JIT disabled when practical. Run the silent JIT fixture
  for fallback fixes. Report which paths were verified and whether a new
  package was built and tested on Xbox.
