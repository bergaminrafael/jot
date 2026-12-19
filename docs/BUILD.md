# Developing Jot

## Build on Ubuntu 24.04

Start from a checkout or extract the release's `jot-source.tar.gz`. Run commands from the directory containing `CMakeLists.txt`.

```bash
sudo apt-get update
sudo apt-get install --no-install-recommends build-essential cmake ninja-build \
  ca-certificates curl patch python3 qt6-base-dev qt6-qpa-plugins qt6-wayland \
  libqt6svg6 libssl-dev libpcre2-dev fonts-dejavu-core desktop-file-utils diffutils git shellcheck
./tools/fast-qsci
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure --timeout 60
./build/jot
```

For Ubuntu 26.04 add `qt6-svg-plugins`. On the original development machine with Qt runtimes and build tools already installed, `./tools/ubuntu-deps` can extract missing development packages into `.deps/usr` without sudo. Run it before `./tools/fast-qsci`. This helper expects Ubuntu's multiarch layout.

The QScintilla build verifies the pinned upstream archive, applies the [accessibility and text layout patch](../tools/qsci-offsets.patch) and builds the shared library with qmake6. Source releases include the upstream archive in `.deps/qsci`, so this step does not require a second download. Set `JOBS=2` to limit parallelism. For a quick development build with system QScintilla headers and libraries installed, skip this step and configure from a fresh checkout. Release packaging requires the patched build.

## Test and benchmark

CTest exercises external file changes, conflicting saves, recovery after interrupting writes to session files and the session index, keyboard and mouse editing, folder navigation, search, formatting, line transforms, synchronized comparison, single-instance forwarding and restart after a forced termination. The tests use temporary directories. In a desktop session, `editor_gtk3` repeats the editor suite with Qt’s GTK platform theme, which can change fonts and dialog buttons. It is skipped without `WAYLAND_DISPLAY` or `DISPLAY`. Run the benchmark separately.

```bash
cmake --build build --target jot_bench
export QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME='' QT_QPA_PLATFORMTHEME_QT6=''
for mode in log long tabs; do
  ./build/jot_bench "$mode"
done
```

Each mode creates temporary ASCII logs padded with spaces. `log` opens 100 MiB with 128-byte lines. `long` opens eight 1 MiB lines. `tabs` opens four 25 MiB files and edits each one.

Timings cover window creation, opening cached files through the first capture, typing near the end, a synchronous session checkpoint and a second checkpoint after editing one tab again. Each stage reports the process peak resident memory so far. These tests exclude compositor latency and cold disk reads. Long Unicode lines still use Qt’s full layout algorithm.

## Architecture

- [main.cpp](../src/main.cpp) owns the session lock and passes file arguments to an existing instance over a local socket.
- [window.cpp](../src/window.cpp) manages tabs, commands and snapshots. Only the GUI thread reads the editor widgets. A single background writer commits session data.
- [editor.cpp](../src/editor.cpp) and [selection.cpp](../src/selection.cpp) handle QScintilla, UTF-8 byte offsets, highlighting, transformations and multiple cursors.
- [folder.cpp](../src/folder.cpp) browses the active directory with a read-only Qt file system model.
- [search.cpp](../src/search.cpp) runs PCRE2 directly over Scintilla’s UTF-8 buffer. [markup.cpp](../src/markup.cpp) and [lines.cpp](../src/lines.cpp) implement text transformations.
- [ruff.cpp](../src/ruff.cpp) optionally runs Ruff on stdin and only applies output to an unchanged buffer. The editor suite tests formatting when Ruff is installed and the missing-tool message otherwise.
- [comparison.cpp](../src/comparison.cpp) sends anonymous in-memory files to the system GNU diff in a worker and aligns the two read-only views using its line ranges.
- [files.cpp](../src/files.cpp) handles explicit disk saves. [session.cpp](../src/session.cpp) writes recovery copies separately, then atomically replaces the JSON index.

## Build a release

The [workflow](../.github/workflows/linux.yml) checks branches, pull requests and manual runs on Ubuntu 24.04 x86_64. It uploads a downloadable build for 14 days. The build has read-only repository access. Only pushes of matching version tags run the separate publish job with write access.

To verify the release locally, use a clean Git checkout with the intended source committed. Run the build and tests above, then run the following commands.

```bash
./tools/package
bash tests/install_test.sh
```

The installer tests use a temporary home, mock the GitHub downloads and run the packaged application. They cover a pinned version, an update, corruption, conflicting paths, offline installation and removal with preserved drafts.

For a new release, update the version in `CMakeLists.txt`, commit it and push the branch. After CI passes, tag the same commit. For example, the initial release uses these commands.

```bash
git tag -a v0.1.0 -m "Jot 0.1.0"
git push origin v0.1.0
```

A tag must match the compiled version exactly. The release job verifies SHA-256 checksums after transferring the tested artifacts, then publishes the existing tag with the [GitHub CLI](https://cli.github.com/manual/gh_release_create). Its assets are the Linux archive, matching source archive, installer and checksum manifest. The [latest release link](https://docs.github.com/en/repositories/releasing-projects-on-github/linking-to-releases) becomes usable after the first stable release.

The default installation target is `bergaminrafael/jot`. Forks can set `JOT_REPO=owner/repository` in the environment of the installer or change the default and documentation before publishing.

## Roadmap

See the [project roadmap](../ROADMAP.md) for release priorities and planned features (in Brazilian Portuguese).
