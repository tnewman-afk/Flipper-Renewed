# Momentum Pro development guidance

This is Thomas's private development fork of Next-Flip/Momentum-Firmware.
The owner explicitly authorised replacing the inherited upstream AI policy on
5 October 2026. AI-assisted changes are permitted in this fork.

* Preserve upstream GPL-3.0 licensing, attribution, and source history.
* `main` is the only branch and the source of truth. Do not recreate `dev`.
* Every app and library is bundled as plain files, so a plain clone builds.
  Do not reintroduce submodules; bring upstream Momentum updates in by copying.
* Preserve existing BadKB scripts and migrate existing Bluetooth settings safely.
* Document supported scripting syntax and unsupported device-specific features.
* Test parser behaviour and build changed firmware components before claiming
  success. Hardware pairing and reconnect checks must be labelled unverified
  unless performed on a physical Flipper Zero.
* Do not submit AI-authored contributions to upstream Momentum.
