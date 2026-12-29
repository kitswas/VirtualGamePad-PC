# Command-line Options

`VGamepadPC` accepts the following command-line options. Run
`VGamepadPC --help` to see them on your installed version.

| Option | Behavior |
| --- | --- |
| `--start` | Launch the app and start the server automatically. |
| `--log-level <level>` | Set the minimum log severity written to the log file: `debug`, `info`, `warning`, `critical`, or `off`. Default: `info`. |
| `--help` | Print usage and exit without opening a window or creating a log file. |
| `--version` | Print the application version and exit without opening a window or creating a log file. |

## `--start`

Opens the main window and clicks **Start** once, as if you had clicked it
yourself. The app stays in the server screen until you stop the server, which
returns to the main menu as usual. This is intended for desktop autostart
entries, launchers, and shortcuts.

- A failed start shows the same error dialog as a manual start.
- Multi-instance behavior is unchanged: launching another instance still opens
  its own window and can start another server for local multiplayer.
- The app is still a Qt GUI application and shows its window. On Linux it
  requires a display (X11 or Wayland); `--start` does not add headless or
  system-tray operation.

## `--log-level`

Sets the minimum severity written to the application log file. Values are
case-insensitive:

| Value | Behavior |
| --- | --- |
| `debug` | Write all compiled-in debug messages: periodic connection stats in Release builds, plus verbose packet, gamepad, and UI diagnostics in Debug builds. |
| `info` | Write informational messages and higher (default). |
| `warning` | Write warnings and higher. |
| `critical` | Write critical errors and fatal messages. |
| `off` | Suppress regular messages; fatal messages are still written before the app aborts. |

Logs are written to the log file only; console behavior is unchanged. An
invalid value prints an error and help text to stderr and exits with a failure
status. Run `VGamepadPC --help` to discover the option. Use `debug` when
troubleshooting noisy gamepad or network issues; per-packet diagnostics are only
compiled into Debug builds.
