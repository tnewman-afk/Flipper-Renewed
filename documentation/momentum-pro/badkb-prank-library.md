# BadBT prank library

The firmware ships 52 harmless prank scripts in `SD/badusb/Pranks`, one folder per target:

* `Android/`
* `Windows/`
* `iOS/` (iPhone and iPad)

They play music, change the volume, open web pages, show messages and move windows around. None of them deletes files, changes passwords, installs anything, sends messages or collects data, and every script says how to undo it.

Use them only on devices you own, or on a friend's device with their permission.

## Using them

1. Open **BadBT**, browse to `Pranks`, pick the folder for the target and select a script.
2. Choose USB or Bluetooth in **Config**. Bluetooth needs the target to be paired first.
3. In **Config**, set the keyboard layout to the target's layout. Scripts that type text depend on it.
4. Press **OK** to run. **Back** stops a script at any time.

Every script is DuckyScript 3 (`REM DUCKY3`, see [DuckyScript 3](ducky-script-3.md)). The settings worth changing are `DEFINE` lines at the top. Examples:

* `#WAIT` / `#LOAD`: raise these for a slow phone or network.
* `#PRESSES`: the number of volume presses.
* `#MESSAGE`, `#SAY`, `#TEXT`: the words that get typed or spoken.

Each file's header explains what it does, how to undo it and any limits.

## Android

Android's keyboard shortcuts open the default apps: `GUI b` browser, `GUI u` calculator, `GUI m` maps, `GUI e` email, `GUI i` settings. Media keys work over both USB and Bluetooth.

| Script | What happens | Undo |
| --- | --- | --- |
| Rickroll | New browser tab plays the classic music video fullscreen with sound, volume to max | Back, close tab, volume down |
| Volume_Max | Media volume to max | Volume down |
| Play_Max_Volume | Resumes the last media app, volume to max | Pause, volume down |
| Volume_Rollercoaster | Volume sweeps up and down in waves, ends at max | Volume down |
| Silence | Pauses media, volume to zero | Volume up, play |
| DJ_Skip | Skips to the next track every few seconds | Pick a song |
| Close_App | Backs out of the open app to the home screen | Reopen the app |
| Brightness_Max / Lights_Out | Screen brightness to max / min (auto-brightness turns off) | Quick settings |
| Calculator_Hello | Calculator shows 0.7734 ("hELLO" upside down) | Clear |
| Ghost_Message | Slowly types a spooky message into the open text box, never presses Enter | Delete the text |
| App_Carousel | Opens browser, calculator, maps, email and settings in turn, ends at home | — |
| Poltergeist | Random home/back/app/brightness/volume actions for a while, ends at home | Auto-brightness back on |
| Hacker_Typer | hackertyper.net in a new tab, random keys pour out "hacking" code | Close tab |
| Nap_Time | Turns the screen off | Power button |

YouTube's mobile site always starts videos muted and has no key to unmute them. So both Rickrolls load the desktop page (`&app=desktop`), press media Stop, then `k` to play with sound. Stop first means `k` always starts the video, whether or not the browser autoplayed it.

## Windows

Most Windows scripts start with `GUI r` (the Run box). They open the default browser, Notepad, Calculator or a hidden PowerShell window.

| Script | What happens | Undo |
| --- | --- | --- |
| Rickroll | Default browser plays the video fullscreen with sound, volume to 100 | Esc, close tab, volume down |
| Volume_Max | Unmutes, volume to 100 | Volume down |
| Play_Max_Volume | Play/pause for the open media app, volume to 100 | Play/pause, volume down |
| Volume_Rollercoaster | Volume sweeps 0↔100 in waves, ends at 100 | Volume down |
| Silence | Play/pause, volume to 0 | Volume up |
| Mute_Toggle | Mutes or unmutes | Run again |
| Close_Window | Alt+F4 on the window in front (unsaved work still prompts) | Reopen |
| Show_Desktop | Windows+D | Windows+D |
| Window_Shuffle | Alt+Tab at random moments | Click your window |
| Fake_Update | Fullscreen fake "Working on updates" page (fakeupdate.net) | F11 / Esc, close tab |
| Hacker_Typer | Fullscreen hackertyper.net with random keys | F11, close tab |
| Hacker_Console | Green "SYSTEM BREACH" console scrolling the C: folder tree (read-only) | Close the window |
| Ghost_Notepad | Notepad, new tab, a spooky message typed with human timing | Close tab, Don't save |
| Talking_PC | Built-in Windows voice speaks a sentence | — |
| Popup_Message | Message box with your text | OK |
| Beep_Melody | A short beep scale | — |
| Magnifier_Zoom | Magnifier zooms in | Windows+Esc |
| High_Contrast | High-contrast theme on (left Alt+left Shift+Print Screen, then Yes) | Same shortcut |
| Narrator_Surprise | Narrator reads the screen aloud | Ctrl+Windows+Enter |
| Drunk_Mouse | The pointer wanders by itself, never clicks | Wait |
| Caps_Lock_Disco | Caps Lock light flickers, ends as it started | — |
| Calculator_Party | Five Calculator windows | Close them |
| Lock_PC | Locks the PC (Windows+L) | Sign in |

PowerShell one-liners escape `$` as `\$`, because DuckyScript 3 would otherwise read it as a variable. Run-box commands stay under the box's 259-character limit.

## iPhone and iPad

These are built from iOS hardware-keyboard shortcuts and the bundled `Demos/demo_ios.txt`:

* `GUI h`: home screen.
* `GUI SPACE`: Spotlight, which is used to open apps by name.
* `GUI t`: new Safari tab.
* `GUI n`: new note.
* `GUI SHIFT 3`: screenshot.
* Media keys: volume, play/pause and next track.

**None of them has been run on an Apple device yet.**

| Script | What happens |
| --- | --- |
| Rickroll | Safari via Spotlight, new tab, video plays with sound (desktop page, Stop then `k`), volume to max |
| Volume_Max, Play_Max_Volume, Silence, Volume_Rollercoaster, DJ_Skip | Same as Android, 16-step iOS volume |
| Go_Home | Cmd+H to the home screen |
| Hacker_Typer | hackertyper.net in a new Safari tab |
| Calculator_Hello | Calculator via Spotlight, cleared, 0.7734 |
| Ghost_Note | Notes via Spotlight, new note, spooky message |
| App_Carousel | Safari, Calculator, Notes, Weather, Clock in turn via Spotlight |
| Poltergeist | Random home / Spotlight / Calculator / volume blips, ends at home |
| Screenshot_Surprise | Takes a screenshot |
| iPad_Globe_Tour | Globe+C / Globe+N / Globe+A (iPadOS shortcuts), then home |

## What was tested, and how

Every script is checked by `tests/momentum_pro/test_bundled_scripts.py`, which runs in CI. Each one is run through the production DuckyScript 3 interpreter (`helpers/ducky3.c`). Every command, key name, media key and mouse value it produces is then checked against BadKB's own tables. Scripts that use randomness are also run with real random numbers.

The Android and Windows scripts were also **replayed on real devices** with `tests/momentum_pro/badkb_replay.py`. The tool expands a script with the same interpreter and then sends each key the closest way the host allows:

* **Android:** `adb shell input`, using the key codes Android's `Generic.kl` assigns to the Flipper's HID usages.
* **Windows:** SendInput with virtual keys and scan codes. Typing stops if a terminal, editor or the Claude window is in front.

This shows what each host does with the keys. It does **not** exercise the Flipper's USB or Bluetooth HID link, so running from a Flipper remains **unverified** (see [hardware checks](hardware-checks.md)). Audible steps were tested with the device muted, and Rickroll's volume-up presses were left out of its replay. Volume-up itself was tested by Volume_Max.

Android test device: Xiaomi 2509FPN0BC, HyperOS on Android 17, Brave as the default browser, over adb.

| Android script | Result |
| --- | --- |
| Rickroll | Desktop page loads in a new tab; Stop then `k` plays with sound enabled; `f` goes fullscreen |
| Volume_Max | 40 → 150 of 150 |
| Play_Max_Volume | Paused video → playing |
| Volume_Rollercoaster | Full sweeps observed, ends at 150 |
| Silence | 40 → 0 |
| DJ_Skip | Key reaches the media session. A YouTube video in a browser has no "next track", so skipping itself was not seen |
| Close_App | Calculator → home screen |
| Brightness_Max / Lights_Out | 255 / 1 (manual mode) |
| Calculator_Hello | MIUI Calculator cleared, shows 0.7734 |
| Ghost_Message | Text typed into Brave's address bar |
| App_Carousel | Each shortcut opened its app; ends at home |
| Poltergeist | Random run ends at home |
| Hacker_Typer | Code streams on hackertyper.net |
| Nap_Time | Screen turned off |

Not available on this phone, so not used: `GUI n` (notifications), `GUI TAB` / `ALT TAB` (recents), and typing on the home screen to search apps. Brave turns a typed `data:` URL into a search, which ruled out an offline fake-hacked page.

Windows test machine: Windows 11 Home, Firefox as the default browser.

| Windows script | Result |
| --- | --- |
| Rickroll | Firefox blocked autoplay; Stop then `k` played it; fullscreen |
| Volume_Max | 20 → 100 |
| Play_Max_Volume | Paused video → playing |
| Volume_Rollercoaster | 78 → 56 → 32 → 10 … ends at 100 |
| Silence | → 0, muted |
| Mute_Toggle | Muted, then unmuted |
| Close_Window | Closed a Calculator window |
| Show_Desktop | Desktop shown; Windows+D restored the windows |
| Window_Shuffle | Front window changed; Alt released afterwards |
| Fake_Update, Hacker_Typer | Fullscreen pages shown |
| Hacker_Console | Green "SYSTEM BREACH" window scrolling the tree |
| Ghost_Notepad | Message typed into a new tab; existing tabs untouched |
| Talking_PC, Beep_Melody | Hidden PowerShell started with the right command (speaker muted, sound not heard) |
| Popup_Message | Message box shown |
| Magnifier_Zoom | Magnifier started; Windows+Esc closed it |
| Narrator_Surprise | Narrator started; the same shortcut stopped it |
| Drunk_Mouse | Pointer moved |
| Caps_Lock_Disco | Light toggled; ended in the starting state |
| Calculator_Party | Five Calculator windows |
| High_Contrast | **Unverified**: Windows ignores injected keys for this accessibility shortcut, so only a real keyboard (or Flipper) can trigger it |
| Lock_PC | **Not run**, to avoid locking the test machine |

## Replaying a script yourself

```sh
python tests/momentum_pro/badkb_tools.py                      # check every bundled prank
python tests/momentum_pro/badkb_replay.py dry Pranks/iOS/Rickroll.txt
python tests/momentum_pro/badkb_replay.py android Pranks/Android/Volume_Max.txt
python tests/momentum_pro/badkb_replay.py windows Pranks/Windows/Popup_Message.txt --skip-media VOLUME_UP
```

On Windows the interpreter is built and run inside WSL (it needs `gcc`). `android` uses `adb` from `PATH`, `$ADB` or the Android SDK folder. `--skip-media` leaves out the named media keys, and `--speed 2` halves every delay.
