# Why people choose each firmware

The trade-off is between a vendor-supported baseline, compatibility with upstream fixes and the amount of interface control. The projects describe what they ship. The [community discussion of firmware choices](https://www.reddit.com/r/flipperhacks/comments/1wngg4w/what_is_the_best_custom_firmware_for_flipper_zero/) provides examples of personal preferences. It cannot establish failure rates or an overall winner.

| Choice | Reasons to use it | What Renewed carries forward |
| --- | --- | --- |
| [Official firmware](https://github.com/flipperdevices/flipperzero-firmware) | Flipper Devices maintains the release process, documentation and reference SDK. It is a useful starting point when diagnosing a hardware or app issue. | The official changes already in the common history, deep sleep and the standard updater format. |
| [Unleashed](https://github.com/DarkFlippers/unleashed-firmware) | Users who want the familiar interface with additional features value the continuing stream of fixes. Its development history also contains work on memory use and loading features on demand. | The integrated snapshot includes on-demand plugins and file handling changes. |
| [Momentum](https://github.com/Next-Flip/Momentum-Firmware) | Asset packs, animation options, menus, shortcuts and a large bundled app set are strong reasons to choose it. The cost of a particular pack or workload varies. | The base, settings and menu conventions, the extra-app revision and the local Momentum Pro work. The visible settings app is called Renewed. |

## Decisions for Renewed

**Keep the existing user setup.** The local merge uses Momentum's lock menu and menu styles. Unleashed's separate Quick Settings panel and alternate menu implementation are absent. The [merge record](MergeNotes.md) lists the choices. Verifying the same app paths across builds covers packaging. It leaves behaviour and old user settings to check on a device.

**Measure the battery claim.** The [official standby test](https://blog.flipper.net/1-month-battery-life-with-firmware-update/) is useful for setting conditions. [Momentum issue 218](https://github.com/Next-Flip/Momentum-Firmware/issues/218) and [issue 242](https://github.com/Next-Flip/Momentum-Firmware/issues/242) are reports worth reproducing under controlled settings. They cannot tell us how long either firmware will last on a particular device. See the [measurement plan](Battery.md).

**Track compatibility by revision.** The local snapshot uses SDK API 88.38. Matching a major version alone cannot ensure every imported symbol is present or that private structures have identical layouts. Build against this SDK when possible. The [review](Review.md) records the source pins and known gaps.
