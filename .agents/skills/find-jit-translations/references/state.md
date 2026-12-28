# State and verification

Create the local state directory lazily. Save only normalized, hash-validated
collector findings in its `evidence` directory. Merge findings by source PC
within their header pair so a shorter capture or log rotation cannot erase
previously validated evidence. Incorporate pending findings from earlier runs
when the latest capture no longer contains them. Reuse findings for an old
guest only when the target library hash and executable offset still match the
current guest. Use the current module base to calculate its absolute PC.

Use `verified.json` with `schema` equal to `1` and an `entries` array. Each
entry contains `library`, `library_sha256`, `offset` (lowercase hex without
`0x`), `image_sha256`, `native_sha256`, and `implementation` (a scanner or
seed file path, or `existing AOT`). The first three fields identify the entry
across rebases. The guest hash pair identifies the exact build checked.

1. Read the current `aot-identity.json` and confirm that its identity matches
   the actual artifacts with `tools/aot_audit.py identity`. Reuse an exact
   verified guest and entry match without rechecking its dispatch table. For
   a different guest with the same library hash, check dispatch again before
   skipping implementation. A receipt for another library build or an entry
   missing from current dispatch does not close the finding.
2. Write candidate absolute PCs as ASCII hex, one per line, and run
   `python tools/verify-aot-coverage.py <guest-dir>/pvz2_native.dll <guest-dir>/symbols.json <entries.txt>`
   on a nonempty batch. If the DLL cannot be checked, leave the affected
   entries pending. For missing dispatch entries, check smaller batches as
   needed to distinguish covered entries from gaps. The normal build checks
   its seed set, so explicitly check the candidate PCs as well.
3. Record only entries with confirmed dispatch in a normal AOT build. Store
   the verified guest hash pair and update it after successful revalidation.
   Merge by the stable entry key and preserve unrelated receipts. Serialize
   writes per state directory and read, merge, and atomically replace JSON
   under that lock. Leave malformed state intact and report it. Keep completed
   receipts out of disposable build output and use the build source as the
   durable implementation.
