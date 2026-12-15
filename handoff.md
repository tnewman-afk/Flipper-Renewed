# Flipper Renewed handoff

15 December 2026 · F7 development build · branch `main` (the only branch; `dev` was retired the same day)

[Interface and controls](documentation/renewed/Interface.md) · [Device checklist](documentation/renewed/TestPlan.md) · [Build instructions](ReadMe.md#build-and-check)

![Host-rendered previews of the updater, first-run tour, Ribbon, BadBT and Security Key](documentation/renewed/images/interface.png)

## Result

The revamp is implemented and committed locally. The complete updater is `flipper-z-f7-update-renewed-dev-ca409205.tgz`, built from `ca4092055`. Later changes cover the host tests, screen previews, generated header whitespace and documentation. No device was flashed. Use a spare card and test accounts with independent recovery. The USB passkey implementation is experimental.

## Goal recovered from the interrupted session

The owner asked for confirmation that the earlier Codex work reached the fork, a consistent Renewed identity including the updater, a distinctive interface chosen by comparing alternatives, a BadBT view of devices and profiles, quick access to a physical security key, on-device infrared sequence recording and simpler Sub-GHz navigation. The open-ended request for a distinctive feature led to per-app recent files and Smart Learn.

## Where Claude stopped

The earlier Codex commits from `7f0894fe0` through `a3a9a1d57` were already on `origin/dev` when work resumed. The remote branch was checked directly. Local `dev` was three commits ahead. The repository also had `main` at `9991e327d` and two detached comparison worktrees at `9991e327d` and `ce5e7e0e3`. There was no stash or alternate implementation to merge.

| Recovered work | State at interruption |
| --- | --- |
| `3d543f6c3` | Renewed updater, completion page, wordmark, animations, pack migration and wording. The old first-run tour remained. |
| `344e83a53` | Ten menu studies, Ribbon, recent-file routing and settings migration. The design write-up was still open. |
| `223484c04` | BadBT rename, five profiles, device history and switching. The draft referenced `3aecf81c2` before an amendment. |
| Working tree | Partial Security Key app, CTAP implementation, storage and host tests. The scene wiring, desktop shortcut, first-run tour, new IR and Sub-GHz work, packaging and documentation were unfinished. |

Claude wrote the original `handoff.md` just before the usage limit. The file was untracked. Its checklists mixed plans and implemented work. The current handoff records the checked source and built package.

## Completed after recovery

| Commit | Change |
| --- | --- |
| `7e1129bab` | Finished Security Key, HID request handling, account choice, PIN entry, passkey management, U2F compatibility and Hold Up. Protected existing identities from partial files and failed reads. |
| `dda9918b1` | Added multi-remote IR recording, undo, naming, preview, playback and Smart Learn. Connected `.irs` files to Archive and the existing launch paths. |
| `16c150d01` | Reorganised Sub-GHz, added a guide and made the analyser shortcut visible. |
| `2bc489798` | Replaced seven first-run frames, refreshed generated asset packs before packaging, expanded app and resource checks and added CI test steps. An intermediate updater contained 159 obsolete Momentum pack files left in the build cache. The corrected updater excludes them. |
| `ca4092055` | Unified old app-name handling in the menu editor, launcher and keybind settings. Separated Security Key PIN retries from the desktop failed-unlock counter and added lockout feedback. |

The new work remains local. The previous publication request concerned the earlier Codex edits. Publishing the revamp to the fork remains a separate owner decision. No upstream submission was made. Keep the history, GPL attribution and bundled sources as described in [AGENTS.md](AGENTS.md). Since `9cfe4de64` the extra apps and all libraries are plain files in this repository, not submodules.

## How to use it

- **Ribbon** uses Left and Right for apps and Up and Down for rows. OK opens the app, a recent file or a Settings page. The main menu starts in Ribbon on upgrade and remembers subsequent style choices. See [the ten concepts and final comparison](documentation/renewed/Interface.md#how-the-menu-was-chosen).
- **BadBT** opens device history with Down when idle in Bluetooth mode. OK picks the profile previously used by the selected device. History holds 16 observed entries across five profiles. Previously paired devices populate the list on reconnect. A profile can have multiple hosts. Removing history and unpairing a profile are separate actions.
- **Security Key** opens on Hold Up by default. Existing custom assignments are preserved. A PIN-locked desktop requires a normal PIN unlock first. Back returns to the unlocked desktop. This differs from the draft proposal to run an external app above the lock screen. A keypad-only lock keeps the normal unlock gesture.
- **Infrared** offers Sequences → Create sequence. Pick a remote and press the desired buttons. Each selection sends once and records a copy. Back pauses for undo, remote changes or Stop and save. A saved sequence previews before Run, including when opened from Favourites, a shortcut or Ribbon. Smart Learn searches local decoded controls from one sample and lets the owner test and save a suggested remote.
- **Sub-GHz** groups Standard and Advanced under Add manually. In Find frequency, OK opens Read at the selected frequency. Hold OK saves and stays. The draft ideas for automatic modulation changes and immediate retransmission were exploratory. The implemented changes focus on navigation and a direct read workflow.

## Storage and compatibility

| Data | Notes |
| --- | --- |
| `/ext/.recents` | Up to 200 lines of `opens last-unix-time path`, newest first. Ribbon shows up to 40 files per app, ranked by opens that count half after four weeks. Bare paths from earlier builds convert on the next open. |
| `/ext/badusb/.badbt.devices` | Device addresses, profile associations, user labels and connection history. Existing script, profile and `bad_kb.fap` paths are retained. |
| `/ext/u2f/` | `key.u2f` and `cnt.u2f` are shared with U2F. `passkeys.u2f` holds at most 24 discoverable credentials, with device-bound encryption and a chained integrity check. Treat the device, software, card and any backups as trusted. Deleting the Archive token affects all registrations. |
| `/ext/infrared/*.irs` | Version 1 stores up to 32 inline decoded or raw steps, 2,048 raw timings total and delays of 100 ms to 10 s after the first step. Playback is checked every 100 ms and Back stops between steps. |

USB support includes U2F and a subset of CTAP 2.0 with ES256, self-attestation and local verification. The client PIN protocol and USB reset are disabled. The stored passkeys depend on the Flipper, its SD data and supported host behaviour. Physical encryption, browser sign-in, interoperability and security have not been independently validated. Never make this build the only route to an account.

## Verification

- `.\fbt.cmd updater_package -j4` completed on Windows. The F7 firmware uses **878,340 bytes** of 880,640, leaving **2,300 bytes** before the pinned radio at `0x080D7000`. Keep substantial new code in external apps and check this boundary on every build.
- `tests/renewed/check_package.py` verified the radio image, CRCs, 2,103 resource digests, all 274 app and 123 plugin manifests at API 88.39, the seven-frame tour, pack names and the five revised app names and imports. The comparison retained all 397 app and plugin paths from `renewed-dev-bf89ded0`, the earlier archived package available locally.
- All 14 local host suites passed. Coverage includes 68 interpreter cases, 14 adapter cases, Bluetooth profile isolation, device history, memory, compression, power, ESP, loader aliases, IR recording and replay, the local TV library match, 3,000 mutated CTAP requests, independently checked signatures, HID cancellation, PIN retries and storage faults across 243 identity states. The host storage tests simulate the filesystem and hardware encryption boundary.
- A separate check matched the Renewed wordmark inside both the packaged updater and the firmware. All seven first-run frames and the completion splash matched the compiled source art byte for byte. Regenerating the brand art in a temporary build directory reproduced all 52 files.
- The GUI harness rendered 79 frames across 22 scenes using the firmware drawing code with simulated input. The guide shows the selected screens. These are host previews.
- Windows used Clang for host builds. The three legacy suites used a temporary GCC-compatible command wrapper with a Windows `getline` substitute and relaxed conversion warnings. The Linux CI jobs were updated and have not been run remotely for these local commits.
- The pinned external sources still produce pre-existing warnings, including invalid manifest IDs `.cli_gui` and `.f0_mtp`. Neither causes a missing path relative to the earlier package.

**Updater SHA-256**

```text
b6257f1fe4aeb78825f3daa873ba0ee2e9d3a5f4b4778b46e8d2605ee8fb2ecf
```

To check a fresh local build from the repository root, use the following commands. Pass `--baseline` with an archived updater to repeat the path comparison.

```powershell
.\fbt.cmd updater_package -j4
$pkg = Get-ChildItem dist/f7-C -Filter 'flipper-z-f7-update-*.tgz' | Sort-Object LastWriteTime -Descending | Select-Object -First 1
python tests/renewed/check_package.py $pkg.FullName
Get-FileHash -LiteralPath $pkg.FullName -Algorithm SHA256
```

## Work that still needs hardware

Use the [acceptance checklist](documentation/renewed/TestPlan.md). Prioritise a backed-up upgrade and fresh boot, saved-menu migration, BadBT pairing and reconnection, USB and browser trials on disposable accounts, IR timing and matching with owned appliances, Sub-GHz read navigation and runtime memory headroom. Record the package hash and results. A host test or successful build cannot establish these outcomes.
