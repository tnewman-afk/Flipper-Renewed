# Flipkey

FIDO2 passkeys and U2F security key over USB HID and NFC. The user guide is
[documentation/renewed/Interface.md](../../../documentation/renewed/Interface.md#flipkey-passkeys-and-security-key).

## Origin

Flipkey is built on [ZeroFIDO](https://github.com/MinorGlitch/zerofido) 0.8 by
Alex Stoyanov, copied from commit `358ef94d1047`. ZeroFIDO is
licensed under GPL-3.0-or-later, like this firmware, and keeps its copyright headers.
`crypto/micro_ecc` is micro-ecc by Kenneth MacKay under the BSD 2-clause licence.
Flipkey is not affiliated with or endorsed by the ZeroFIDO project, Flipper Devices
or the FIDO Alliance, and is not FIDO certified.

## Changes from ZeroFIDO

- Bundled as the `u2f` app named Flipkey, so `apps/USB/u2f.fap`, the Hold Up
  shortcut, Archive's U2F Token entry and saved Security Key shortcuts keep working.
- Built with both transports (the upstream `full` profile). USB is the default.
- U2F uses the long-standing `/ext/u2f` files. A device key written without a
  `Mac` line by earlier apps is accepted once and rewritten with one. Version 1
  counters are corrected. The factory certificate sealed with the factory key loads,
  so it is not replaced by a generated one.
- Passkeys, the PIN and settings live in `/ext/apps_data/flipkey`.
- On-screen name changed from ZeroFIDO to Flipkey.

To bring in a newer ZeroFIDO, copy its `src/` over this folder and reapply the
changes above. Host tests: `tests/flipkey/run_native.py` (ZeroFIDO's native
suites) and `tests/flipkey/test_u2f_compat.py`.
