# Version

[![Version CI](https://github.com/arkhipenko/Version/actions/workflows/ci.yml/badge.svg)](https://github.com/arkhipenko/Version/actions/workflows/ci.yml)

Compact firmware version for embedded devices: `TYPE.VARIANT.PATCH[-TAG]`.

One small C++ class that parses a version from text or hex, prints it into a char buffer, packs it into 32 bits, and answers the two questions a device asks about another piece of firmware or data: "can I use it?" (compatibility) and "is it newer?" (ordering).

- Version 2.0.0, BSD 3-Clause license.
- Char arrays only. No heap allocation, no `printf`, no Arduino dependency: it builds with plain C++11 on Arduino cores, ESP-IDF and a Linux host.
- The Arduino `String` API of version 1.x is available for migration when `VERSION_STRING_API` is defined.

## Concept

A version has three numbers and an optional label:

| Field | Range | Meaning | Example |
|---|---|---|---|
| TYPE | 0-255 | Product type or generation. Different types never share firmware. | `4` = fourth-generation device |
| VARIANT | 0-255 | Hardware variant of that type: different pins, sensors, radio, memory. Firmware for one variant generally does not run on another. | `1` = board revision with the new sensor |
| PATCH | 0-65535 | Release number within TYPE.VARIANT. Higher is newer. It has no minor/patch split. | `70` = 70th release |
| TAG | up to 32 characters | Informational label such as `rc9` or `beta`. Ignored by every comparison. | `rc9` |

`4.1.70-rc9` therefore reads as: device type 4, hardware variant 1, release 70, labelled rc9.

TYPE.VARIANT says **what the device is**. PATCH says **what it runs**. That split is the difference from semantic versioning. In semver, MAJOR.MINOR describe how the software changed. Here they describe the hardware the software is built for.

The C++ accessors keep the semantic-versioning names: `major()` is TYPE, `minor()` is VARIANT, `patch()` is PATCH, `tag()` is TAG.

### Three forms of the same version

| Form | Value for 4.1.70-rc9 | Produced by | Carries TAG |
|---|---|---|---|
| String | `"4.1.70-rc9"` | `toString(buf, size, true)` (without `true` the tag is omitted) | yes |
| Hex | `"04010046"` | `toHexString(buf, size)` | no |
| Number | `0x04010046` | `number()`, or `VERSION_NUMBER(4, 1, 70)` at compile time | no |

```
number() = 0x04 01 0046
              |  |  |
              |  |  +-- PATCH    0x0046 = 70
              |  +----- VARIANT  0x01   = 1
              +-------- TYPE     0x04   = 4
```

Numeric order of `number()` is the same as version order, so packed values can be compared directly. They fit in 4 bytes, which is why they are used in BLE advertising data and DFU records. The hex form is the same 4 bytes as text.

## Compatibility scenarios

`compatible(other, option)` answers "can this be used here?". It looks only at TYPE and VARIANT, never at PATCH.

| Option | Older name | Compatible when | Typical use |
|---|---|---|---|
| `VERSION_COMP_TYPE_VARIANT` (default) | `VERSION_COMP_MAJOR_MINOR` | same TYPE and same VARIANT | Firmware images. A binary is built for one board. |
| `VERSION_COMP_TYPE` | `VERSION_COMP_MAJOR_ONLY` | same TYPE, any VARIANT | Anything shared by all variants of a product: settings files, a data or BLE protocol, a companion app, a cloud API. |
| `VERSION_COMP_ANY` | `VERSION_COMP_NONE` | always | Tools that serve every product, for example a factory station that only records the version. |
| `VERSION_COMP_MINOR_ONLY` | | same VARIANT, any TYPE | Kept for existing code. Variant numbers only mean something within one type, so avoid it. |

`canReplace(current, option, policy)` answers the whole update question in one call: both versions are valid, they are compatible under `option`, and the offered version is ordered against `current` as `policy` requires:

| Policy | Offered version must be |
|---|---|
| `VERSION_REPLACE_NEWER` (default) | newer than current |
| `VERSION_REPLACE_NOT_OLDER` | the same or newer: reinstall allowed |
| `VERSION_REPLACE_ANY` | anything: downgrade allowed |

"Newer" follows `compare()`: TYPE, then VARIANT, then PATCH. With the default `VERSION_COMP_TYPE_VARIANT` the first two are equal, so it comes down to PATCH.

### Worked example

The device runs `4.1.70`. Several versions are offered to it:

| Offered | TYPE + VARIANT | TYPE only | ANY | `canReplace(device)`: firmware update |
|---|---|---|---|---|
| `4.1.72` | yes | yes | yes | yes |
| `4.1.72-rc1` | yes | yes | yes | yes (tag ignored) |
| `4.1.70` | yes | yes | yes | no: same release (yes with `VERSION_REPLACE_NOT_OLDER`) |
| `4.1.69` | yes | yes | yes | no: older (yes with `VERSION_REPLACE_ANY`) |
| `4.2.90` | no | yes | yes | no: built for another board |
| `5.1.90` | no | no | yes | no: another product type |
| `4.1` | - | - | - | no: invalid |

`compatible()` does not look at validity: an invalid version is 0.0.0 and is compared as such. `canReplace()` rejects invalid versions on either side.

### Scenario 1: TYPE + VARIANT (firmware image)

The image must be for this product and this board, and it must be newer. These are the `canReplace()` defaults.

```cpp
const Version device(4, 1, 70);

bool firmwareAdmissible(const char* offeredText, bool allowDowngrade = false) {
    Version offered(offeredText);
    return offered.canReplace(device, VERSION_COMP_TYPE_VARIANT,
                              allowDowngrade ? VERSION_REPLACE_ANY : VERSION_REPLACE_NEWER);
}
```

### Scenario 2: TYPE only (shared by every variant)

A settings file or protocol version written for type 4 works on every type-4 board, whatever its release.

```cpp
bool settingsAdmissible(const Version& offered) {
    return offered.canReplace(device, VERSION_COMP_TYPE, VERSION_REPLACE_ANY);
}
```

### Ordering across variants

`compare()` and the operators `== != < <= > >=` order by TYPE, then VARIANT, then PATCH. So `4.2.1 > 4.1.70`. That is useful for sorting and for exact matches. `comparePatch()` compares PATCH alone and only makes sense between versions of the same TYPE and VARIANT.

## The TAG

- It is a label, not part of the version's value. `4.1.70-rc9 == 4.1.70`.
- The hex and number forms drop it. A device that stores or advertises `number()` cannot tell `4.1.70-rc9` from `4.1.70`.
- Practical rule: give a release candidate and the final release **different PATCH numbers**. If both are 4.1.70, a device on the candidate sees the final as "same release" and does not update.
- Tags longer than 32 characters (`VERSION_TAG_LEN`) are truncated.

## Parsing

```cpp
Version a("4.1.70");                        // format detected automatically
Version b("04010046");                      // 8 hex digits
Version c(" v4.1.67-rc9\r\n");              // whitespace trimmed, leading v allowed
Version d(text, VERSION_STRING);            // force a format
Version e(payload, payloadLen);             // not NUL-terminated, e.g. a BLE value
if ( !d.isValid() ) { /* reject */ }
```

| Format | Accepts |
|---|---|
| `VERSION_AUTO` (default) | Text containing `.` is parsed as `VERSION_STRING`, anything else as `VERSION_HEX`. |
| `VERSION_STRING` | Optional `v` or `V`, then `TYPE.VARIANT.PATCH` in decimal and in range, then optionally `-TAG` with at least one character. Nothing else. |
| `VERSION_HEX` | Exactly 8 hex digits, either case, no `0x`. |

With a length, the text ends at `len` or at the first NUL, whichever comes first. Surrounding spaces, tabs, CR and LF are ignored. Anything else gives an invalid version: `isValid()` is false and the value is 0.0.0 with an empty tag. A failed parse never leaves part of a value behind.

| Input | Result |
|---|---|
| `4.1.70`, `v4.1.70`, `04.01.0070` | 4.1.70 |
| `4.1.67-rc9` | 4.1.67, tag `rc9` |
| `04010046`, `0401004F` | 4.1.70, 4.1.79 |
| `300.1.1`, `1.2.70000` | invalid: out of range |
| `1.x.3`, `1.2`, `1.2.3.4`, `1.2.3-`, `1.2.3+build` | invalid: malformed |
| `zz010046`, `0x010046`, `0401004` | invalid: not 8 hex digits |

A `const char*` converts to `Version` implicitly, so `if ( v >= "4.1.0" )` works.

## Output

```cpp
char text[VERSION_STRING_SIZE];     // 47: the longest version with the longest tag, plus NUL
char hex[VERSION_HEX_SIZE];         // 9
Serial.println(v.toString(text, sizeof(text), true));
printf("%s\n", v.toHexString(hex, sizeof(hex)));
```

Both return the buffer, so they can be used inline. A buffer that is too small receives an empty string, never a truncated version. A NULL buffer or size 0 returns `""`.

## Compile-time constants

`VERSION_NUMBER(type, variant, patch)` is the packed `number()` as a constant expression. It works in static initializers, `case` labels and `static_assert`. It cannot be used in `#if` because it contains casts. Fields are masked to 8, 8 and 16 bits, the same as the constructor's parameter types.

```cpp
const uint32_t kFirmware = VERSION_NUMBER(4, 1, 70);    // 0x04010046
const Version  firmware(kFirmware);

switch ( record.fwVersion ) {
    case VERSION_NUMBER(4, 1, 70): ...
}
```

## API

| Member | Description |
|---|---|
| `Version()` | Invalid 0.0.0. |
| `explicit Version(uint32_t number)` | From `number()`. Always valid. `Version(0)` is ambiguous with the text constructor; write `Version()` or `Version((uint32_t) 0)`. |
| `Version(uint8_t type, uint8_t variant, uint16_t patch, const char* tag = NULL)` | Always valid. A NULL tag means no tag. |
| `Version(const char* text, versionStringType_t format = VERSION_AUTO)` | Parse. Check `isValid()`. |
| `Version(const char* text, size_t len, versionStringType_t format = VERSION_AUTO)` | Parse at most `len` characters. |
| `isValid()` | False after a failed parse or for the default constructor. |
| `major()`, `minor()`, `patch()` | TYPE, VARIANT, PATCH. |
| `tag()` | TAG as `const char*`, never NULL. |
| `toString(buf, size, withTag = false)`, `toHexString(buf, size)` | Write into `buf` and return it. See Output. |
| `number()` | Packed 32-bit form. |
| `compare(v)` | -1, 0 or 1 by TYPE, VARIANT, PATCH. Tag ignored. |
| `== != < <= > >=` | Same order as `compare()`. |
| `comparePatch(v)` | -1, 0 or 1 by PATCH only. |
| `compatible(v, option = VERSION_COMP_TYPE_VARIANT)` | See Compatibility scenarios. |
| `canReplace(current, option = VERSION_COMP_TYPE_VARIANT, policy = VERSION_REPLACE_NEWER)` | See Compatibility scenarios. |
| `setPatch(uint16_t)` | Changes PATCH, for example to force an update by posing as release 0. |
| `VERSION_NUMBER(t, v, p)` | Compile-time packed number. |
| `VERSION_STRING_SIZE`, `VERSION_HEX_SIZE`, `VERSION_TAG_LEN` | 47, 9, 32. |
| `VERSION_LIBRARY_VERSION`, `VERSION_LIBRARY_VERSION_STRING` | `20000` and `"2.0.0"`. For `#if` checks. |

All getters and comparisons are `const` and take `const Version&`, so constants and temporaries work: `if ( v >= Version(4, 1, 0) )`.

Memory: `sizeof(Version)` is 38 bytes (measured on a 64-bit host). Nothing allocates.

## Arduino String API (opt-in)

Define `VERSION_STRING_API` to get the String API of version 1.x back. Prefer a build flag for the whole project (`build_flags = -D VERSION_STRING_API` in `platformio.ini`). In the Arduino IDE, which has no per-sketch build flags, `#define VERSION_STRING_API` before `#include <Version.h>` also works, because every String method is inline in the header and the class layout does not change. See `examples/StringApi`.

| String API | Char API replacement |
|---|---|
| `Version(const String& text, format = VERSION_AUTO)` | `Version(text.c_str(), format)` |
| `String toString(bool withTag = false)` | `toString(buf, sizeof(buf), withTag)` |
| `String toHexString()` | `toHexString(buf, sizeof(buf))` |
| `String type()` (deprecated) | `tag()` |
| `static String left(const String&, uint16_t n)`, `right(...)` | `String::substring()`, or `strncpy()` on a char array |
| `static int32_t hex2dec(const String&)` (skips non-hex characters) | `strtol(text, NULL, 16)` (stops at the first non-hex character) |

Each String call allocates on the heap. These methods exist for migration and may be removed in a later major version.

## Upgrading from 1.x copies

Copies of this library exist in many projects under several variants, all labelled 1.0.0 or 1.0.1. Version 2.0.0 changes the following:

| Change | Effect on existing code |
|---|---|
| String methods need `VERSION_STRING_API`. | Without it, calls such as `v.toString()`, `Version(someString, ...)` or `Version::right(...)` fail to compile. Either define the macro or move to the char API (table above). |
| Text constructors default to `VERSION_AUTO` (was `VERSION_HEX`). | Valid 8-digit hex strings parse as before. Dotted strings now parse correctly instead of being misread as hex (`"4.1.1234"` was 4.1.4660). |
| Parsing is strict. | Input that used to give a wrong but "valid" value is now invalid: `"1.x.3"` (was 1.0.3), `"300.1.1"` (was 44.1.1), `"zz010046"` (was 0.1.70). |
| A leading `v` is accepted. | `"v4.1.70"` was 0.1.70, now 4.1.70. |
| `compare()` and `comparePatch()` return -1, 0 or 1 instead of a difference. | Code that tests the sign against 0 is unaffected. That covers every caller found. |
| `compare()` works for TYPE 128 and above. | It used to return the wrong sign. |
| `comparePatch()` works for PATCH above 32767 on AVR. | It used to overflow a 16-bit `int`. |
| `setPatch()` is part of the library. | Previously only in the smartcuffs gen4 copy. |
| Suffix renamed TAG. | `tag()` returns `const char*`. `type()` exists only with `VERSION_STRING_API`. `VERSION_TYPE_LEN` still works. |

Code that must build against both old and new copies can test `#if defined(VERSION_LIBRARY_VERSION) && VERSION_LIBRARY_VERSION >= 20000`.

## Examples, tests and CI

- `examples/Basic`: create, parse, print and compare.
- `examples/UpdateGate`: the two compatibility scenarios with `canReplace()`.
- `examples/StringApi`: the opt-in String API.
- `tests/host/run.sh`: unit tests on Linux with `g++`. The char API is built with no Arduino headers on the include path. The String API is built against a small stand-in for Arduino `String`. Each build runs once plainly and once under the address and undefined-behavior sanitizers.
- `tests/espidf`: an ESP-IDF project without Arduino (`pio run -d tests/espidf`).
- `.github/workflows/ci.yml`: host tests; the examples with the Arduino CLI on ESP32 and AVR Uno; the examples with PlatformIO on nRF52840 (n-able core); the ESP-IDF build.

Verified locally: the examples compile without warnings from this library (with `-Wall -Wextra`) on ESP32 (`esp32dev`, arduino-esp32 3.3.9), nRF52840 (`generic_nrf52840`, n-able core 0.3.1) and AVR (`uno`, Arduino AVR core 5.2.0). The ESP-IDF project builds with ESP-IDF 5.5.4.

## License

BSD 3-Clause. See `LICENSE.txt`.
