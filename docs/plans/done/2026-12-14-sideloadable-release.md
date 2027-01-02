# Sideloadable release

Milestone 4 is complete when a clean checkout builds a signed package and another tester can install it, supply the game files, and complete the smoke test.

- Automate clean compilation, artifact pairing, package checks, and the desktop AOT probes. Keep a reproducible manual console smoke test for installation, first launch, title screen, a controller-only level, and save reload.
- Document certificate trust, Game classification, compatible APK/OBB versions, and how to provision the game files. Keep APKs, OBBs, translated game binaries, and signing material out of Git.
- For an upstream update, verify the source and game pins, review driver changes, regenerate layout and hook data where the binary layout changes, and repeat startup and console smoke tests before shipping the new version.

[Plans](../README.md)
