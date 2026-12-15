# Flipper Zero RPC protobuf (vendored)

Flipper Renewed keeps the RPC protocol definitions in the firmware tree instead of
tracking one fork as a git submodule. Momentum and Unleashed each extend the official
protocol in their own fork, and the firmware needs both sets of messages:

| Source | Commit | Adds |
| --- | --- | --- |
| [flipperdevices/flipperzero-protobuf](https://github.com/flipperdevices/flipperzero-protobuf) | `1c84fa48` (0.25) | common base |
| [Next-Flip/flipperzero-protobuf](https://github.com/Next-Flip/flipperzero-protobuf) (Momentum) | `ea4f185f` | `ScreenFrame` colours, `gui_send_ascii_event_request` (field 100) |
| [DarkFlippers/flipperzero-protobuf](https://github.com/DarkFlippers/flipperzero-protobuf) (Unleashed) | `d827357e` | GPS location API, network companion proxy (TCP/UDP, HTTP, WebSocket), ranged storage reads (fields 76-90) |

The two forks never reuse each other's field numbers, so the files here are a plain
`git merge` of the two commits above.

The protocol version reported over RPC is the newest `## [major.minor]` heading of
`Changelog` (see `_proto_ver_generator` in `scripts/fbt_tools/fbt_assets.py`). Add a
Changelog entry when you change a `.proto` file here.
