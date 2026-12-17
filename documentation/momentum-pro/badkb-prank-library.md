# BadBT prank library

The firmware ships 76 harmless prank scripts in `SD/badusb/Pranks`, one folder per target:

* `Android/` (15)
* `Windows/` (23)
* `iOS/` (26, iPhone and iPad)
* `Ghost_Texter/` (12, any device)

They play music, change the volume, open web pages, show messages and move windows around. None of them deletes files, changes passwords, installs anything or collects data, and every script says how to undo it. Only the Ghost_Texter scripts press Enter after typing, so in an open chat they send a message: see [Ghost Texter](#ghost-texter).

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

These use iOS hardware-keyboard shortcuts:

* `GUI h`: home screen.
* `GUI SPACE`: search, which is used to open apps by name.
* `GUI l` then `GUI a`: Safari's address bar, with anything already in it selected so the new address replaces it. **iPhone Safari ignores `GUI t` (new tab)**, so pages load in the current tab.
* `GUI n`: new note.
* `GUI SHIFT 3`: screenshot.
* `CTRL GUI q`: lock the screen (works on iPhone too).
* Media keys: volume, play/pause, next track and screen brightness. In the Camera app volume-up is the shutter.

| Script | What happens | Undo |
| --- | --- | --- |
| Rickroll | Safari, video plays with sound (desktop page, Stop then `k`), volume to max | Back, volume down |
| YouTube_Roulette | Same, with one of six classic videos at random | Back, volume down |
| Volume_Max, Play_Max_Volume, Silence, Volume_Rollercoaster, DJ_Skip | Same as Android, 16-step iOS volume | Volume |
| Brightness_Max / Lights_Out | Screen brightness to max / min | Control Center |
| Brightness_Rollercoaster | Fades dark and back three times, ends at max | Control Center |
| Lock_Phone | Locks the screen | Unlock |
| Go_Home | Cmd+H to the home screen | Reopen the app |
| Photo_Bomb | Opens Camera and takes five photos with volume-up | Delete the photos |
| Fake_Hacked | Green "iPhone HACKED" page with a counter, then "Just kidding" | Back |
| Fake_Update | Never-ending "Installing iOS 99" page | Back |
| Spotlight_Seance | Slowly types spooky questions into search, deleting each | — |
| Countdown_Note | New note counting down from 10 to "BOOM!" ... "just kidding" | Delete the note |
| Wiki_Rabbit_Hole | A new random Wikipedia article every few seconds | Back |
| Hacker_Typer | hackertyper.net in Safari with random keys | Back |
| Calculator_Hello | Calculator, cleared, 0.7734 | Clear |
| Ghost_Note | New note with a slow spooky message | Delete the note |
| App_Carousel | Safari, Calculator, Notes, Weather, Clock in turn | — |
| Poltergeist | Random home / search / Calculator / volume blips, ends at home | — |
| Screenshot_Surprise | Takes a screenshot | Delete it |
| Safari_Zoom | Zooms the open Safari page all the way in | Cmd+0 |
| iPad_Globe_Tour | Globe+C / Globe+N / Globe+A (iPadOS only), then home | — |

Fake_Hacked and Fake_Update are built into the address itself (a `data:` URL), so nothing is downloaded. iPhone Safari opens such an address; Brave on Android searches for it instead.

## Ghost Texter

`Ghost_Texter/` has 12 scripts that type one silly message (Boo_Boo_Boo sends "boo" five times) and press **Enter**. In Messages, WhatsApp, Discord and most chat apps Enter sends, so the message goes to whoever the open chat is with. Open the chat yourself first; on someone else's phone only with their permission. They type plain ASCII, so the same files work on iPhone, Android and Windows.

Poo_Poo_Head, Ghost, Pineapple_Pizza, Cheese (two messages), Cat_Takeover, Robot, Potato, Rickroll_Link, Squirrel, Little_Dance, Fart, Boo_Boo_Boo. Undo: delete or unsend the message.

## What was tested, and how

Every script is checked by `tests/momentum_pro/test_bundled_scripts.py`, which runs in CI. Each one is run through the production DuckyScript 3 interpreter (`helpers/ducky3.c`). Every command, key name, media key and mouse value it produces is then checked against BadKB's own tables. Scripts that use randomness are also run with real random numbers.

The Android and Windows scripts were also **replayed on real devices** with `tests/momentum_pro/badkb_replay.py`. The tool expands a script with the same interpreter and then sends each key the closest way the host allows:

* **Android:** `adb shell input`, using the key codes Android's `Generic.kl` assigns to the Flipper's HID usages.
* **Windows:** SendInput with virtual keys and scan codes. Typing stops if a terminal, editor or the Claude window is in front.

This shows what each host does with the keys. It does **not** exercise the Flipper's USB or Bluetooth HID link, so running the Android and Windows scripts from a Flipper remains **unverified** (see [hardware checks](hardware-checks.md)). Audible steps were tested with the device muted, and Rickroll's volume-up presses were left out of its replay. Volume-up itself was tested by Volume_Max.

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

### iPhone, from a real Flipper

The iOS scripts were run **from a Flipper Zero over Bluetooth** on the owner's iPhone. The Flipper was plugged into a PC only for control: `tests/momentum_pro/flipper_cli.py` uploads a script, opens BadBT with it and presses OK through the Flipper's command line, and the owner reported what the phone did.

| iPhone script | Result |
| --- | --- |
| Go_Home | Left the open app for the home screen |
| Lights_Out, Brightness_Max, Brightness_Rollercoaster | Dimmed fully, full brightness, three fades ending bright |
| Lock_Phone | Locked |
| Fake_Hacked, Fake_Update | Pages shown with their counters, once the scripts used `GUI l` (`GUI t` did nothing) and `GUI a` (text left in the address bar had broken the first try) |
| Spotlight_Seance | Questions typed and cleared one by one |
| Countdown_Note | New note with the countdown |
| Photo_Bomb | Photos taken: keyboard volume-up fires the shutter |
| All other iOS scripts and Ghost_Texter | Reported working by the owner; not watched one by one |
| iPad_Globe_Tour | **Not tested**: needs an iPad |

Dropped after testing, at the owner's request: Ice_Cream_Run (Apple Maps links opened a "no webpage" error) and Tab_Party, later Site_Tour (iPhone Safari cannot open new tabs from the keyboard, and the same-tab version did not work; the cause was not investigated).

## Replaying a script yourself

```sh
python tests/momentum_pro/badkb_tools.py                      # check every bundled prank
python tests/momentum_pro/badkb_replay.py dry Pranks/iOS/Rickroll.txt
python tests/momentum_pro/badkb_replay.py android Pranks/Android/Volume_Max.txt
python tests/momentum_pro/badkb_replay.py windows Pranks/Windows/Popup_Message.txt --skip-media VOLUME_UP
python tests/momentum_pro/flipper_cli.py COM5 run /ext/badusb/Pranks/iOS/Go_Home.txt   # from a real Flipper
```

On Windows the interpreter is built and run inside WSL (it needs `gcc`). `android` uses `adb` from `PATH`, `$ADB` or the Android SDK folder. `--skip-media` leaves out the named media keys, and `--speed 2` halves every delay.
