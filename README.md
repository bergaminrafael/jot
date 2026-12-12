# Jot

[Português do Brasil](README.pt-BR.md) · [Build and release guide](docs/BUILD.md)

Jot is a small Linux text editor for drafts, logs, and structured text. Paste something into a new tab, close the window, and pick up where you left off. Give it a filename only when you want to save it to disk.

![Jot editing a JSON file beside an untitled draft](docs/jot.png)

The interface is in Brazilian Portuguese. Jot uses Qt 6 and a patched QScintilla. It runs on Wayland and X11.

## Install or update

After the first stable [release](https://github.com/bergaminrafael/jot/releases), run the following command on **Linux x86_64**.

```bash
curl -fsSL https://github.com/bergaminrafael/jot/releases/latest/download/install.sh | bash
```

The installer checks the package against the release's SHA-256 manifest and runs a startup check before switching versions. It installs under `~/.local/opt/jot`, links `~/.local/bin/jot` and adds a desktop entry. It does not use sudo, edit your shell profile or change your default editor. Restart Jot to use an update.

Piping to Bash executes code from this repository. The checksum detects a damaged download. It cannot protect against a compromised release. To review the script before running it or install a specific version, download it first.

```bash
curl -fsSLo install.sh https://github.com/bergaminrafael/jot/releases/latest/download/install.sh
less install.sh
bash install.sh --version v0.1.0
```

For a build from **GitHub Actions**, download the `jot-linux-x86_64` artifact from a trusted run, unzip it and run `bash install.sh --local` in that folder. This also works before the first release.

Run `jot` or `jot file.json notes.txt`. If `~/.local/bin` isn't on your PATH, use `~/.local/bin/jot` or open Jot from the app menu.

To remove Jot and keep the session, run `bash install.sh --uninstall` from a downloaded copy, or use the release installer.

```bash
curl -fsSL https://github.com/bergaminrafael/jot/releases/latest/download/install.sh | bash -s -- --uninstall
```

## Requirements

Release builds target Ubuntu 24.04 x86_64 and have also been tested on Ubuntu 26.04. Jot bundles the patched QScintilla library. It uses your system's Qt 6.4 or newer, Qt SVG and platform plugins, OpenSSL 3 and desktop fonts. If those libraries are missing, install them once before running the installer.

```bash
# Ubuntu 24.04
sudo apt install libqt6widgets6t64 libqt6network6t64 libqt6svg6 libssl3t64 libpcre2-8-0 qt6-qpa-plugins qt6-wayland

# Ubuntu 26.04
sudo apt install libqt6widgets6 libqt6network6 qt6-svg-plugins libssl3t64 libpcre2-8-0 qt6-qpa-plugins qt6-wayland
```

For other distributions or architectures, see [building from source](docs/BUILD.md).

## Editing

| Action | Shortcut |
| --- | --- |
| New draft, rename draft | Ctrl+N, F2 |
| Open, save, save as | Ctrl+O, Ctrl+S, Ctrl+Shift+S |
| Switch tabs, close tab | Ctrl+Tab, Ctrl+W |
| Quit and keep the session | Ctrl+Q |
| Toggle sidebar, wrap lines | Ctrl+B, Alt+Z |
| Search, next match, previous match | Ctrl+F, F3, Shift+F3 |
| Select the next occurrence | Ctrl+D |
| Add or remove a cursor | Ctrl+click or Alt+click |
| Select a column | Ctrl+drag, Alt+drag or Alt+Shift+↑/↓ |
| Select characters or words at every cursor | Shift+←/→ or Ctrl+Shift+←/→ |
| Return to one cursor | Esc |
| Format JSON | Ctrl+Shift+F |

To quote the first word on several lines, start at the first column, extend down with Alt+Shift+↓, press Ctrl+Shift+→ and type a double quote. Each selection ends at its own word boundary. Quotes, backticks and opening brackets wrap the selected text.

The menu also offers JSON compaction, bytewise sorting and duplicate line removal. Choose a syntax highlighter from the status bar.

## Drafts and current limits

Closing the window saves the session. Closing a tab asks before discarding pending edits. Jot keeps **unencrypted** recovery copies in `$XDG_STATE_HOME/jot/session` (normally `~/.local/state/jot/session`). It schedules background saves every 900 ms while editing. A crash can lose recent edits. Only an explicit save writes changes back to the original file.

Jot currently accepts UTF-8 files up to 256 MiB. Automatic highlighting is disabled for newly opened files above 8 MiB. JSON formatting accepts up to 8 MiB at a time. Extremely long lines and large selections can use significant memory. The [build guide](docs/BUILD.md) includes tests, architecture notes and planned work.

## License

Copyright © 2026 Rafael Bergamin. Licensed under [GNU GPL version 3 only](LICENSE), without warranty. See [third-party notices](THIRD_PARTY.md).
