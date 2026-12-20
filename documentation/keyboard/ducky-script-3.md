# DuckyScript 3 language support in Flipper Renewed

## Enabling the new interpreter

Add this exact comment on its own line:

```text
REM DUCKY3
```

The marker can follow a first-line `ID`, `BLE_ID` or `BT_ID` directive. Without the marker, BadKB uses its original interpreter: existing commands, literal strings containing `$` or `#`, timing and `REPEAT` behaviour remain unchanged. You do not have to convert old scripts.

Files remain plaintext `.txt` scripts in `SD/badusb`. Do not compile them into Hak5 `inject.bin`; Flipper Renewed does not decode that format. Command and variable names are case-sensitive. LF and CRLF line endings are accepted. Leave the keyboard layout set for your host in Config.

This is an independently implemented compatible language core, not a complete Rubber Ducky emulator or official Hak5 implementation. DuckyScript and USB Rubber Ducky are Hak5 trademarks. The [official quick reference](https://documentation.hak5.org/hak5-usb-rubber-ducky/duckyscript-tm-quick-reference) is the syntax reference; the support table below is authoritative for this fork.

For ready-made examples, see the [prank library](badkb-prank-library.md) in `SD/badusb/Pranks`.

## First script

Open a blank text editor on your own connected device, select the matching USB or BLE connection in BadKB, then run:

```text
REM DUCKY3
DELAY 1000
DEFINE #TITLE Flipper Renewed
VAR $remaining = 3
WHILE ($remaining > 0)
    STRINGLN #TITLE: line $remaining
    $remaining = ($remaining - 1)
END_WHILE
```

It types three numbered lines. `STRING` types text; `STRINGLN` also presses Enter. Delays use milliseconds. Flipper Renewed additionally allows `DELAY 0` as a no-op and an expression such as `DELAY ($remaining * 100)`.

## Variables, constants and expressions

Names starting with `_` are reserved for supported internal variables. Variables use `$NAME`, hold unsigned 16-bit values from 0 through 65535, and are global across functions. `TRUE` is 1 and `FALSE` is 0. Arithmetic wraps to 16 bits: `65535 + 1` becomes 0 and `0 - 1` becomes 65535. Division is integer division; dividing or taking a modulus by zero reports a script error. Decimal and hexadecimal literals are accepted. Negative literals are unary operations and wrap to unsigned values.

```text
VAR $count = 5
$count = ($count + 1)
VAR $mask = 0x00FF
VAR $flag = TRUE
```

`DEFINE #NAME value` defines a textual constant before execution. It can contain text or an expression, may reference another constant, and may be used before its definition. Duplicate definitions and recursive expansion are errors.

| Category | Operators |
| --- | --- |
| Arithmetic | `+ - * / % ^` (`^` means exponentiation) |
| Comparisons | `== != < <= > >=` |
| Logical | `&& || !` |
| Bitwise | `& | << >> ~` |
| Assignment | `=` |

Use explicit parentheses as in the official examples. The interpreter also implements conventional precedence and right-associative exponentiation. Logical AND/OR short-circuit: the skipped operand does not call functions or evaluate a division by zero. Shifts by 16 or more return 0.

Flipper Renewed expands numeric variables directly in strings and numeric command parameters. This is an extension that often removes the need for a TRANSLATE helper. Identifiers stop at punctuation; `$count_suffix` is a different variable from `$count`.

```text
STRINGLN Count: $count
STRING Price: \$5
STRING Literal variable: \$HOME
```

Escape a literal dollar sign with `\$` in new-mode strings. Unknown variables report an error. `\\` emits a literal backslash. Unmarked legacy strings require no escaping. `#NAME` expands known constants; other hashes remain literal.

## Conditions and loops

```text
IF ($count > 3) THEN
    STRINGLN Large count
ELSE IF ($count == 3) THEN
    STRINGLN Exactly three
ELSE
    STRINGLN Small count
END_IF

WHILE ($count > 0)
    STRINGLN $count
    $count = ($count - 1)
END_WHILE
```

Blocks can nest. Each VM step returns to BadKB's worker, so loops and function execution remain interruptible. Infinite loops are allowed; use the Flipper's stop control to exit. There is no implicit iteration limit on the device. Use finite loops for initial tests.

## Functions and return values

Functions take no arguments and access global variables. They can be called before their definition, from another function, or inside expressions. A function can type text and delay before returning a value; the interpreter resumes the waiting expression afterwards.

```text
REM DUCKY3
FUNCTION DOUBLE_COUNT()
    RETURN ($count * 2)
END_FUNCTION

VAR $count = 3
VAR $result = DOUBLE_COUNT()
IF ($result == 6) THEN
    STRINGLN Result: $result
END_IF
```

`RETURN` with no value and falling through `END_FUNCTION` return 0. `RETURN` outside a function is an error. Nested function declarations and parameterised functions are unsupported; nested calls and bounded recursion are supported. All variables reset when a script starts again.

## Text blocks and comments

```text
REM_BLOCK Notes for this script
These lines are ignored.
END_REM

STRING
    These fragments
    join together.
END_STRING

STRINGLN
	First line
	Second line
END_STRINGLN
```

`STRING` blocks strip leading whitespace and concatenate lines without Enter. `STRINGLN` blocks emit Enter per line, remove one leading tab and preserve other indentation/trailing spaces. In the example above, `\t` represents an actual tab in the file, not two literal characters. Text inside a string block is literal text even when it looks like `IF` or `DEFINE`.

## Reusable extension wrappers

```text
EXTENSION GREETING
    VERSION 1.0
    FUNCTION GREET()
        STRINGLN Hello from Flipper Renewed
    END_FUNCTION
END_EXTENSION
GREET()
```

The wrapper and VERSION metadata produce no keys; supported code inside runs normally. No extension is fetched automatically and no online Payload Studio version check occurs. Extensions using unsupported device variables or commands still fail. Conditional compilation directives are not implemented.

## Randomisation and jitter

```text
$_RANDOM_MIN = 100
$_RANDOM_MAX = 500
VAR $pause = $_RANDOM_INT
DELAY $pause

$_JITTER_MAX = 40
$_JITTER_ENABLED = TRUE
STRINGLN Typing with variable spacing
```

`$_RANDOM_INT` reads a fresh value each time, inclusively between the minimum and maximum. Defaults are 0 and 9. Random values use Flipper's hardware RNG; Hak5 `seed.bin` and deterministic seeding are not used. Jitter adds 0 through `$_JITTER_MAX` milliseconds to each delayed string-character interval. Its default maximum is 20 ms and it starts disabled. Existing fixed string delays are retained and jitter is added to them.

Single-character commands: `RANDOM_LOWERCASE_LETTER`, `RANDOM_UPPERCASE_LETTER`, `RANDOM_LETTER`, `RANDOM_NUMBER`, `RANDOM_SPECIAL` and `RANDOM_CHAR`.

## Supported commands and hardware differences

| Feature | Support |
| --- | --- |
| Existing Momentum keyboard keys/modifier combinations, mouse and media commands | Retained on USB/BLE. `MEDIA` holds play, pause, stop and track keys for 100 ms, like a tap |
| Existing `DELAY`, default delays, string delays, `STRING`, `STRINGLN`, `REPEAT`, `HOLD`, `RELEASE`, `WAIT_FOR_BUTTON_PRESS`, `ALTCHAR`, `ALTSTRING`, `SYSRQ`, `GLOBE` | Retained; new mode also substitutes variables/constants |
| `VAR`, assignments, `DEFINE`, operators, conditions, loops, functions and returns | Implemented |
| `REM_BLOCK`, string blocks, extension wrappers and VERSION metadata | Implemented |
| `INJECT_MOD`, `RESET`, `STOP_PAYLOAD`, `RESTART_PAYLOAD` | Implemented; RESET releases held keys; restart resets variables, delays and held keys |
| Random-character commands, `$_RANDOM_MIN`, `$_RANDOM_MAX`, `$_RANDOM_INT`, jitter variables | Implemented using hardware RNG |
| `LED_R`, `LED_G`, `LED_OFF` | Flipper notification LED mapping |
| `WAIT_FOR_CAPS_ON/OFF/CHANGE`, `WAIT_FOR_NUM_ON/OFF/CHANGE`, `WAIT_FOR_SCROLL_ON/OFF/CHANGE` | USB only; host must send HID LED feedback; waits can be stopped |
| `SAVE_HOST_KEYBOARD_LOCK_STATE`, `RESTORE_HOST_KEYBOARD_LOCK_STATE` | USB only; restore presses differing lock keys |
| `$_CAPSLOCK_ON`, `$_NUMLOCK_ON`, `$_SCROLLLOCK_ON`, saved variants | USB only |
| `$_CURRENT_VID`, `$_CURRENT_PID` | USB only, byte-swapped values as in the official reference |
| `$_CURRENT_ATTACKMODE` | Reports 1 (HID); this app does not expose other attack modes |
| First-line `ID`, `BLE_ID`, `BT_ID` | Existing Momentum configuration syntax retained; place before `REM DUCKY3` |
| `ATTACKMODE`, SAVE/RESTORE_ATTACKMODE, HID+storage switching and HID serial configuration | Unsupported; use BadKB Config and existing Momentum tools |
| HIDE/RESTORE_PAYLOAD, EXFIL/keystroke reflection, storage activity commands | Unsupported |
| BUTTON_DEF/END_BUTTON, ENABLE/DISABLE_BUTTON and related internal variables | Unsupported; Flipper retains its UI controls |
| OS fingerprinting/internal enumeration counters, `$_OS`, seed/keycode random variables, conditional compilation | Unsupported |
| Hak5 compiled bytecode (`inject.bin`) | Unsupported; use plaintext scripts |

Unsupported named device commands in the preflight list are rejected before execution. Other unknown commands or unsupported internal variables produce a line-numbered error when reached; they are not silently treated as a keyboard's first letter in new mode. Host lock feedback is unavailable through upstream BLE HID, so lock-key features are rejected on BLE.

`REPEAT` repeats the most recently emitted command, using the legacy BadKB repetition mechanism. Use `WHILE` to repeat a block; do not use REPEAT to repeat a function invocation or a structural statement. Character entry is limited by the existing keyboard layout/ASCII map; this change does not add general Unicode typing.

## Resource bounds and errors

| Resource | Maximum |
| --- | ---: |
| Physical lines in an opted-in script | 2048 |
| Source bytes per line, excluding newline | 1023 |
| Expanded output bytes per command | 2047 |
| Variable symbol names used, including internal-variable references | 48 |
| Constants / functions | 16 each |
| Identifier bytes | 31 |
| Constant value bytes | 127 |
| Block nesting | 32 |
| Function call depth | 8 |
| Expression tokens / expression nesting | 64 / 16 |
| Constant expansion nesting | 8 |

These limits apply only to the new interpreter. It indexes source offsets and reads lines from the SD card; it does not keep the whole script in RAM. Syntax errors, undefined variables, recursion limits, overlong lines and unsupported commands show a physical source line number in BadKB. Stop, correct the `.txt` file, then reopen it. Invalid preflight blocks do not initialise HID; closing an invalid script is safe.

Legacy scripts bypass this VM and its bounds. Compatibility is validated by preserving that execution path; hardware acceptance includes running your existing scripts without adding the opt-in marker.
