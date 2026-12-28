# Plan document naming

- Name each plan file under `docs/plans/` as `YYYY-MM-DD-short-description.md`, using the plan's original creation date in ISO format. Prefer its first Git-added date when available.
- Keep the date prefix unchanged when updating a plan or moving it between status folders, and update links when a filename changes.

# Agent notifications

- When `NTFY_URL` is set in the environment or the repository's ignored
  `.env`, run `scripts/send-ntfy.ps1 -Title '<short outcome>' -Message '<handoff>'`
  immediately before the final chat reply. Use a short, action-oriented title
  and a body that conveys the same outcome, verification, and blockers as the
  chat handoff. Summarize to fit ntfy's 4,096-byte UTF-8 body limit and keep the
  title below 1 KB. Leave credentials and private data out of the notification.
- When `NTFY_URL` is configured, run `scripts/send-ntfy.ps1` immediately
  before asking the user a question in chat or through an input tool. Use
  the title `Reply needed in Codex` and include the actual question, any
  answer options, and a prompt to return to the PC to reply. If publishing
  fails, still ask the question in Codex.
- For code changes, include a suggested Conventional Commit title in the final
  chat reply, such as `feat: add build notifications`. Keep it out of ntfy.

# Local build and scratch cleanup

- Start a build or rebuild only after the user explicitly authorizes it. A direct
  request to build counts as authorization.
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

# Controller UI visual checks

- When creating or editing any label, prompt, tutorial, or dialogue that names
  a controller input, always use the matching controller artwork inline at
  the input's position in the text.
- Before changing a shared prompt, text hook, overlay, or viewport transform,
  identify the affected screens and compare against the last accepted captures
  or the screen-specific requirements in `docs/plans/done/2026-12-16-ui-improvement-pack-1.md`.
  Keep unrelated placements intact. Check the rendered frame with the production
  overlay and controller artwork at 1080p and 4K, using the same screen, input
  mode, and UI scale for each before/after pair.
- Include a lawn with Pause and Fast Forward visible. Menu and View overlap
  the upper-left of their respective controls. Check a speech bubble before
  and after advancing with A. The instruction reads “PRESS (A) TO CONTINUE”
  with the glyph between the words and no corner badge. Check the adjacent
  shovel and Plant Food prompts and the native pointer-mode instruction when
  changing shared code.
- Save labeled evidence outside replay scratch and inspect the actual pixels
  for placement, clipping, duplicate glyphs, and text. A successful input
  route or a registered target alone cannot verify a visual change. Report
  any missing resolution, transition, or screen as unverified.

# Long-running automated audits

- Follow [the compatibility audit plan](docs/plans/in-progress/2026-12-20-automated-compatibility-audit.md)
  when implementing or running broad content, gameplay, or screen sweeps.
- Expose audit start/status/report/cancel/resume through the `audit-game`
  function in `dev.ps1`. Once implemented, prefer that development entry point;
  keep its detached execution and report contract identical to the standalone
  audit script.
- Run audits expected to take more than two minutes, or whose duration is
  unknown, through a script that survives the end of the AI turn and writes a
  durable run receipt, status, incremental results, and a final report. Use a
  hidden independent Windows process; do not rely on a foreground tool session
  or a PowerShell job whose lifetime belongs to the launching session. If that
  launcher is not implemented yet, implement and verify it before starting a
  long sweep. Do not claim the proposed plan commands already exist.
- After a bounded startup check (at most 30 seconds), report the run ID, current
  status, report path, and exact status/cancel/resume instructions, then end the
  AI turn. This means yielding the conversation, not cancelling the audit.
  Do not repeatedly poll, sleep, wait on tools, stream logs, or keep the model
  active solely to watch progress. Continue independent useful work only if
  there is such work to do.
- Automatically resume AI analysis only through a supported, verified local
  completion integration that can access this workspace. A background script
  or scheduled process alone cannot resume an AI conversation. Without that
  integration, leave a copyable user resume prompt in the receipt and handoff.
  Never promise automatic resumption without configuring and testing it.
- On a resumed turn, read the concise report and machine-readable status first;
  inspect only relevant failure evidence. Treat an unfinished, interrupted,
  blocked, or cancelled run as incomplete. Preserve partial results and report
  coverage gaps. If the run is still active, report its status and end the turn
  again instead of entering a waiting loop.
- Keep active run artifacts and their pinned build inputs intact. Use the
  runner's cancellation and recovery paths before cleaning owned scratch;
  verify process identity and inactivity before removing stale artifacts.

# Xbox guest translation triage

- When investigating an Xbox guest dispatch miss or reviewing JIT logs for
  missing AOT translations, follow the
  [Xbox translation triage skill](.agents/skills/xbox-translation-triage/SKILL.md).

# Xbox package identity

- After a successful Xbox build or rebuild, deploy the verified signed package
  automatically when a connected Xbox is active and reachable, unless the user
  explicitly asks not to deploy. Check the existing console connection, verify
  the installed identity and version, and report deployment status at handoff.
- Build and deploy Xbox APPX packages as `PvZ2Reflourished`, with family name
  `PvZ2Reflourished_1c7sm03v380bp`. Reuse the existing trusted signing
  certificate and verify the installed identity and version after deployment.
