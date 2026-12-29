# AGENTS.md

## Project Overview

**VirtualGamePad PC** is a cross-platform C++ server application that enables mobile devices to function as virtual game controllers for PC. It receives gamepad input over TCP and translates it into system-level input events.

- **Language**: C++ with Qt6 (Widgets, Network)
- **Build System**: CMake with Ninja, platform presets for Windows/Linux
- **Communication**: TCP server using custom Colfer binary protocol
- **Version**: Check APP_VERSION in CMakeLists.txt

## Architecture

```text
Mobile Client (TCP) -> Server (Qt) -> Data Parser (Colfer) -> Executor -> Platform API (Windows: SendInput/WinRT, Linux: libevdev/uinput)
```

## Instructions

1. Never edit this file.
2. Every line of code is a liability.
3. Build.md contains build instructions.
4. Do not modify anything in third-party-libs and doxygen-awesome-css.
5. Do not modify anything in VGP_Data_Exchange unless explicitly stated.
6. Always run formatters and linters before committing.
7. Do not commit secrets or sensitive information.
8. Do not dump documentation in the Readme.md. Use a separate documentation file for each topic and link to it from the README.md. If usage instructions change, update the README.md accordingly.
9. If edits in one file affect another, update both files to maintain consistency.
10. Deleting/minimizing is better than adding.
11. Single source of truth. Otherwise, bugs follow.
12. Git commits should be atomic and self-contained. Commit message description should be concise and explain why (what's not obvious from the diff). Skip descriptions for small changes.
13. Make no assumptions. Always ask for clarification if needed.
14. Do not implement workarounds or use hacks. Keep the implementation clean and maintainable. If something is not working, fix the root cause instead of patching it.
15. Prioritize simplicity and clarity in code and design.
16. All Python one-shot/automation scripts (not module files) must declare their dependencies (versioned) via [inline script metadata](https://packaging.python.org/en/latest/specifications/inline-script-metadata/#inline-script-metadata).
17. Resource lifecycle should be managed using the `with` statement (in Python), RAII in C++ or equivalent patterns in other languages.
18. Large model (main thread) orchestrates. Subagents are smaller models that carry out well-defined tasks. To avoid concurrent edits to a shared resource, we can have n read-only subagents in parallel or 1 write-capable subagent per resource (like a git worktree, database, directory-tree). Subagent types - investigator (findings with citations), builder (implements a plan), reviewer (cross-checks), and general-purpose. Subagents are not allowed to spawn other subagents. Use subagents to avoid filling up the context window with irrelevant information.
19. State the workspace: branch and worktree are stated before editing and rechecked after any history change.
