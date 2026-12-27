# Releasing

Draft from git history. Confirm each step before relying on it.

## Before tagging

1. `mise run build` passes on Windows and Linux.
2. Play-test a release candidate with a real game, in both gamepad and keyboard/mouse modes.
3. Bump `APP_VERSION` in `CMakeLists.txt`.
4. Check release metadata matches `vX.Y.Z`:
   - Source `tag` in `res/flatpak/io.github.kitswas.VirtualGamePad-PC.yaml`.
   - Latest `<release version="..." date="...">` entry and notes in `res/flatpak/io.github.kitswas.VirtualGamePad-PC.metainfo.xml`.
   - Validate both files with `flatpak-builder-lint` (see [Build.md](Build.md)).
5. Update the `VGP_Data_Exchange` submodule only if the protocol changed.
6. Regenerate docs if the API changed: `mise run docs` (CI also does this).

## Package

```
mise run install
```

Output goes to `./dist` (same layout on Windows and Linux).

## Tag

`git tag -a vX.Y.Z -m "Release vX.Y.Z"` and `git push origin vX.Y.Z`.

## Publish binaries

TODO: the `VGP-builds` repo has a manual workflow ("VGamepad PC produce binaries") that builds from a branch, tag or commit. Document how its artifacts are published, and any Windows installer signing steps.

## Flatpak

Linux Flatpak releases are distributed via Flathub. After pushing the release tag, update the manifest in the Flathub repository (`io.github.kitswas.VirtualGamePad-PC.yaml`):

1. Set the git source `tag` to `vX.Y.Z` and add the matching `commit` SHA. This is a post-tag step because the tagged tree cannot contain its own commit hash.
2. Keep `x-checker-data` and the KDE runtime branch current.
3. Open the Flathub pull request, test the build, then merge it.
