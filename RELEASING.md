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
5. Prepare the release notes for `vX.Y.Z` and update user-facing website/docs that changed in the release.
6. Regenerate docs if the API changed: `mise run docs` (CI also does this).

## Package

```
mise run install
```

Output goes to `./dist`. Both Windows and Linux use the same structure:
`bin/` contains the executable and Qt libraries, with `plugins/` and
`translations/` beside it. Portable settings and profiles live in the folder
that contains `bin/`.

## Tag

`git tag -a vX.Y.Z -m "Release vX.Y.Z"` and `git push origin vX.Y.Z`.

## Publish binaries

1. In the `VGP-builds` repo, run the manual workflow **VGamepad PC produce binaries** with `build_from` set to the release tag `vX.Y.Z` (branch, tag, short SHA, and full SHA are accepted).
2. Download the `Virtual-GamePad-Windows` and `Virtual-GamePad-Ubuntu` artifacts from the workflow run.
3. Create the GitHub release for `vX.Y.Z`, paste the release notes, and attach both zips. The workflow produces zip artifacts only; installers and signing are not automated.

## Flatpak

Linux Flatpak releases are distributed via Flathub. After pushing the release tag, update the manifest in the Flathub repository (`io.github.kitswas.VirtualGamePad-PC.yaml`):

1. Set the git source `tag` to `vX.Y.Z` and add the matching `commit` SHA. This is a post-tag step because the tagged tree cannot contain its own commit hash.
2. Keep `x-checker-data` and the KDE runtime branch current.
3. Open the Flathub pull request, test the build, then merge it.
