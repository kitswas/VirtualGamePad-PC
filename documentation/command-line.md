# Command-line Options

`VGamepadPC` accepts the following command-line options. Run
`VGamepadPC --help` to see them on your installed version.

| Option | Behavior |
| --- | --- |
| `--start` | Launch the app and start the server automatically. |
| `--help` | Print usage and exit without opening a window. |
| `--version` | Print the application version and exit without opening a window. |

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
