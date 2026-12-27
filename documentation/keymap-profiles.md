# Keymap Profiles

The Keyboard/Mouse executor maps gamepad buttons, thumbsticks, and triggers to
keyboard keys and mouse buttons through **keymap profiles**. Each profile is
one INI file. Preferences edits a session draft and writes changes to disk only
when you press **OK**.

## Where profiles are stored

Settings live in `VirtualGamePad.ini`, and profiles live in the application data
directory under `profiles/`, as `<ProfileName>.ini`.

- **Portable build (default):** both directories are the application directory
  (the parent of `bin/`).
- **Installable build (`-DPORTABLE_BUILD=OFF`):** Qt's standard per-user
  locations are used (`~/.config` for settings and `~/.local/share` for
  profiles on Linux; `%LOCALAPPDATA%` for both on Windows).
- **Debug builds:** the application directory is always used.

The exact paths are shown in Preferences' Help dialog. The active profile name
is stored in `VirtualGamePad.ini` under `profiles/active`; the default profile
is `Default`. Profile names may not be empty, start or end with whitespace, end
with a dot, or contain control characters or `<>:"/\|?*`. At least one profile
must remain.

Profile files contain only bindings, thumbstick modes, and trigger thresholds.
They do not contain key labels, so a profile can be shared by copying its
`.ini` file; displayed labels adapt to the receiving keyboard layout.

## Session draft and commit

Preferences opens a `SettingsSession` with in-memory copies of settings and
profiles:

- Switching, creating, or deleting profiles, restoring defaults, and editing
  bindings only change the draft. **Cancel** discards it.
- A new profile starts as a copy of the active profile. Deleting a profile is
  staged and switches away if it was active; the file is removed only on
  commit.
- **OK** stages every profile and the settings in a temporary sibling directory
  and backs up the existing live files. It then replaces each live file using
  `QSaveFile` (atomic per-file replace) and removes deleted profile files only
  after every replacement succeeds. On any failure, newly placed files are
  removed and backups restored, so live files stay unchanged; Preferences shows
  an error and the draft is not applied to the running server.
- Only after a successful commit does the runtime settings snapshot used by the
  server pick up the new values.

## Profile format (schema version 2)

Profiles are INI files read and written with `QSettings::IniFormat`. The
top-level `schema_version` key is written as `2`. Binding entries are stored as
portable tokens:

| Token | Meaning |
| --- | --- |
| `key:0x<hhhh>` | USB HID Keyboard/Keypad page (0x07) usage ID, four hex digits, e.g. `key:0x001a` (W), `key:0x0028` (Enter), `key:0x00e1` (Left Shift). |
| `mouse:left`, `mouse:right`, `mouse:middle` | Mouse buttons. |
| empty value | Explicitly unbound. |

The token prefix and `mouse:` names are case-insensitive, and the `0x` prefix
is optional when reading a key token. Only usages present in the built-in HID
key table are accepted. A missing entry uses its default binding; an invalid
non-empty token logs a warning and falls back to that default.

Keys stored in the file:

- `[buttons]`: `A`, `B`, `X`, `Y`, `LS`, `RS`, `DPADUP`, `DPADDOWN`,
  `DPADLEFT`, `DPADRIGHT`, `VIEW`, `MENU`, `LTHUMB`, `RTHUMB`.
- `[thumbsticks]`: `LeftThumbstickMode`, `RightThumbstickMode` (boolean: `true`
  turns the stick into mouse movement instead of direction keys) plus
  `<Left|Right>Thumbstick<Up|Down|Left|Right>` binding tokens.
- `[triggers]`: `LeftTriggerKey`, `RightTriggerKey` binding tokens and
  `LeftTriggerThreshold`, `RightTriggerThreshold` floats clamped to `0.0`-`1.0`
  (default `0.5`; non-finite values fall back to `0.5`).

Defaults, shown as a complete profile:

```ini
[General]
schema_version=2

[buttons]
A=key:0x0028
B=key:0x0029
X=key:0x00e1
Y=key:0x00e0
LS=mouse:left
RS=mouse:right
DPADUP=key:0x0052
DPADDOWN=key:0x0051
DPADLEFT=key:0x0050
DPADRIGHT=key:0x004f
VIEW=key:0x002b
MENU=key:0x0065
LTHUMB=key:0x00e1
RTHUMB=key:0x00e0

[thumbsticks]
LeftThumbstickMode=false
LeftThumbstickUp=key:0x001a
LeftThumbstickDown=key:0x0016
LeftThumbstickLeft=key:0x0004
LeftThumbstickRight=key:0x0007
RightThumbstickMode=false
RightThumbstickUp=key:0x0052
RightThumbstickDown=key:0x0051
RightThumbstickLeft=key:0x0050
RightThumbstickRight=key:0x004f

[triggers]
LeftTriggerKey=key:0x00e1
LeftTriggerThreshold=0.5
RightTriggerKey=key:0x00e0
RightTriggerThreshold=0.5
```

Saving a profile clears and rewrites the `buttons`, `thumbsticks`, and
`triggers` sections, sets `schema_version=2`, and removes the legacy
`button_display_names`, `thumbstick_display_names`, and `trigger_display_names`
sections.

## Portable key bindings

Keyboard bindings use USB HID physical usage IDs rather than characters, so a
binding refers to the same physical key regardless of keyboard layout or OS.
Mouse buttons are stored as portable enum values.

When a key is captured in Preferences, the OS-native event is converted to a
HID usage: Windows maps virtual-key codes to scan codes and then to HID usages
through the built-in table; Linux maps evdev key codes (X11 native scan codes
minus 8). At injection time the HID usage is mapped back to a Windows scan code
set 1 code or a Linux evdev `KEY_*` code. On Windows the injector sends scan
codes directly, so the active keyboard layout does not remap physical keys.
Keys outside the built-in HID table are ignored during capture.

## Legacy (schema version 1) migration

Older profiles have no `schema_version` or a version below `2`, and contain raw
platform-native codes:

- `0` meant unbound.
- Windows stored virtual-key codes and native mouse codes (`VK_*`).
- Linux stored evdev `KEY_*` codes and native mouse codes (`BTN_*`).

Such profiles stay readable. On load, each numeric entry is converted in
memory to a portable binding: native mouse codes become `mouse:*` tokens, and
key codes are translated to HID usages through the platform conversion tables.
Codes that cannot be converted log a warning and use the entry's default.
Legacy Linux mouse values `1`/`2`/`4` are kept as keys because they collide with
valid evdev key codes.

Migration is written back only when the profile is saved or committed, at which
point the file becomes schema version 2. Any old display-name sections are
ignored on load and dropped on the next save.

## Layout-aware key labels

Preferences displays bindings using `input_keys::KeyLabels`, which resolves a
user-facing label for each binding whenever the UI is refreshed. Labels are
never stored in profiles or settings, so moving a profile to another machine or
layout does not leave stale legends behind.

- **Mouse buttons:** `Left Click`, `Right Click`, `Middle Click`.
- **Windows:** character keys are translated with the active keyboard layout
  (`GetKeyboardLayout(0)` and `ToUnicodeEx` without changing dead-key state);
  other keys use the OS key name (`GetKeyNameTextW`). Layout labels are trimmed,
  limited to four characters, reject `?` and control characters, and single
  letters are uppercased. OS key names are trimmed, limited to 24 characters,
  and reject `?` and control characters.
- **Linux:** when built with `libxkbcommon` (`libxkbcommon-dev`, optional), the
  label comes from the active xkb keymap for the key's evdev code; the same
  normalization rules apply. Without `libxkbcommon`, labels fall back to the
  built-in names.
- **Fallback:** if layout lookup is unavailable or rejected, each HID usage has
  a built-in label from the key table (for example `Left Shift`, `Left Ctrl`,
  `Keypad /`, `Menu`). Bindings fields show these built-in names when no
  `KeyLabels` resolver is attached.
