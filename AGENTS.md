# Local build and scratch cleanup

- Check free space on the repository drive, the work-root drive, and the drive
  that holds `%TEMP%` before packaging, guest compilation, or screen audits.
  Account for the OBB, package staging, the APPX, and per-case replay data.
- Keep the original APK, OBB, startup archive, signing material, and player
  data at their existing locations. Pass the canonical inputs to tools that
  can read them directly. If a probe or packaging step needs a private copy,
  stage it in a project-owned ignored directory and remove it once the run ends.
- Reuse `out/dev-xbox/` and the normal guest build and cache paths. Keep the
  current signed Xbox APPX available for deployment until a replacement is
  verified. Prune superseded APPX files and their staging directories after
  verification unless a package was retained for release or rollback. Keep
  version numbers in the package and deployment records.
- Give each replay or audit its own scratch directory. Use `try/finally` to
  remove the OBB copy and raw frames after each case. Save any required
  screenshots or concise evidence first. Clean copied test profiles, unpacked
  packages, temporary AOT variants, dumps, and generated probes after success,
  failure, or cancellation. At handoff, check ignored `out/`, the configured
  work root, and project-owned `%TEMP%` paths for stale outputs. Verify they are
  inactive and regenerable before removing them.

# Xbox package identity

- Build and deploy Xbox APPX packages as `PvZ2Reflourished`, with family name
  `PvZ2Reflourished_1c7sm03v380bp`. Reuse the existing trusted signing
  certificate and verify the installed identity and version after deployment.
