# Battery life in Flipper Renewed

Official firmware gets about a month of standby; Momentum users commonly report about two weeks.
Two weeks from the Flipper's 2,100 mAh cell is an average of roughly 6 mA, a month roughly
2.9 mA. This page records where the difference comes from and what Renewed does about it.

## Where idle current goes

| Cause | Typical cost | Why |
| --- | --- | --- |
| Settings > System > **Debug** ON (Momentum, official) | ~4x idle current | Turning Debug on also kept the MCU's debug domain powered in Sleep/Stop/Standby (`DBG_STOP` etc.) so an SWD debugger stays attached. The flag survives reboots, and people turn it on to reach debug-only menus |
| **Sleep Method: Legacy** | ~9 mA vs ~1.5 mA | Disables Stop2 deep sleep entirely |
| An **app left open** | Up to legacy-sleep levels | The loader blocks deep sleep while any app without the `InsomniaSafe` flag runs |
| Desktop **animations** | ~1.2 mA | Frame timers wake the CPU and repaint the display several times a second |
| **Heap trace**, Debug/Trace **log level** | small | Extra work on every allocation / log call |
| Bluetooth advertising, FindMy beacons | small, per advertising interval | Radio on at each advertising event |

The Momentum maintainers' own diagnosis of battery reports (issues #112, #218, #220, #242) was
the same list: Debug, Legacy sleep, heap trace or log level left on.

## What Renewed changes

1. **Debug no longer drains the battery by itself.** "Debug" now only unlocks debug-only options
   and keeps SWD reachable while the Flipper is awake. Keeping the debugger attached during
   sleep, the costly part, is a separate setting, **SWD in Sleep**, with the battery warning.
   `sysctl debug 1` in the CLI turns both on, since that is what someone attaching a debugger
   wants.
2. **Battery Doctor** (Settings > Power): shows the current draw and lists every setting above
   that is costing battery, each with a one-press fix.

## Not changed

- Official deep-sleep handling, which Momentum already uses, is unchanged.
- Apps are not closed automatically. Leaving an app open is a choice, but Battery Doctor points it out.

Hardware note: the current figures are from the upstream reports and the STM32WB datasheet.
Renewed's own numbers will be measured on a device; until then they are **unverified**.
