# Battery life and standby testing

Flipper Devices reported **up to a month in idle conditions** with no running apps or active connections. Its [deep sleep article](https://blog.flipper.net/1-month-battery-life-with-firmware-update/) gives about 9 mA before deep sleep and 1.5 mA in a specific deep sleep test. The power during a complete day depends on wakeups, screen time, the SD card, radio activity and accessories. Those figures do not establish the performance of Renewed.

For scale, the nominal [2,100 mAh cell](https://docs.flipper.net/zero/development/hardware/tech-specs) would allow an average of **2.92 mA** over 30 days if all of that capacity were usable. A 24-hour run averaging 2.92 mA would consume 70 mAh. Use the actual full-charge capacity for an aged cell. The device needs a real discharge test before making a runtime claim.

## What changes

- **Settings → System → Debug** keeps the awake debug controls. **SWD in Sleep** separately keeps the debugger active through sleep. The setting now survives a reboot without occupying the boot-mode bits.
- **Renewed → Interface → Graphics → Anim in Dark** defaults to off. When the backlight timer expires, the desktop pauses passive frame updates and rotation. Input resumes playback. Turn the option on to keep animations visible in ambient light. A forced backlight keeps playback active. Apps, notifications, connections and alarms keep their own policies.
- The power service reuses charger data. It avoids opening the notification record on every idle tick and skips unchanged settings writes. The desktop uses its existing tick.
- **Settings → Power → Battery Doctor** checks the sleep debugger, legacy sleep, heap tracing, debug or trace logging, and the requested GPIO 5 V output. Select a flagged row or use **Fix All**. If the operation would switch off an active module supply, the app asks first. Cancelling leaves the settings alone. An all-clear result covers those five items only.

## How to read the estimate

The service records the battery gauge's remaining capacity on the first healthy battery sample after boot or USB power. It counts 5 V output as a load. A failed gauge, charging or USB input clears the measurement. It starts a new window after 45 days to stay within the tick counter range.

The screen says **Measuring** until at least two hours have passed and the reported capacity has fallen by at least 3 mAh. Average current is capacity lost in mAh divided by elapsed hours. Estimated time left assumes the same usage continues. The calculation uses the unrounded rate and the gauge's remaining capacity. A phone connection, an open app or even time spent reading this screen changes the average. A gauge recalibration can skew it.

## Repeatable comparison

1. Use the same Flipper, battery, card, temperature range and starting charge for official, Momentum and Renewed. Keep an independent backup before changing firmware. Record each build hash, charge limit, measured capacity and all settings below.
2. For standby, close apps and unplug USB. Use default deep sleep, no debugging or heap tracing, normal logs, Bluetooth and beacons off, no accessory and a fixed backlight timeout. Let the display time out. Take initial and final capacity readings without leaving a monitoring app open.
3. Run at least 24 hours, then repeat with the same starting conditions. Alternate the build order. Compare the individual runs and spread. If a meter is available, record wakeup spikes and average current separately. USB charging invalidates an unplugged test.
4. Change one variable at a time. Compare **Anim in Dark** off and on, then a realistic day with matched screen time, Bluetooth and app use. Record resets and missed alarms as failures even if current is lower.
5. Confirm a longer endurance result with an actual discharge run before describing it as a month of standby.

| Build and settings | Hours | Start mAh | End mAh | Average mA | Wakeups, resets and notes |
| --- | ---: | ---: | ---: | ---: | --- |
| Official | | | | | |
| Momentum | | | | | |
| Renewed default | | | | | |
| Renewed with Anim in Dark | | | | | |
