# Jot

[Português do Brasil](README.pt-BR.md) · [Build and release guide](docs/BUILD.md) · [Roadmap](ROADMAP.md)

Jot is a small Linux text editor for drafts, logs, and structured text. Paste something into a new tab, close the window, and pick up where you left off. Give it a filename only when you want to save it to disk.

![Jot editing a JSON file beside an untitled draft](docs/jot.png)

The screenshot shows the development build of Jot 0.1.1 with the [Rosé Pine](https://rosepinetheme.com/en/palette/) theme.

The interface is in Brazilian Portuguese. Jot uses Qt 6 and a patched QScintilla. It runs on Wayland and X11.

## Install or update

On **Linux x86_64**, run this command to install the [latest stable release](https://github.com/bergaminrafael/jot/releases/latest).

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

For a build from **GitHub Actions**, download the `jot-linux-x86_64` artifact from a trusted run, unzip it and run `bash install.sh --local` in that folder.

Run `jot` or `jot file.json notes.txt`. If `~/.local/bin` isn't on your PATH, use `~/.local/bin/jot` or open Jot from the app menu.

To remove Jot and keep the session, run `bash install.sh --uninstall` from a downloaded copy, or use the release installer.

```bash
curl -fsSL https://github.com/bergaminrafael/jot/releases/latest/download/install.sh | bash -s -- --uninstall
```

## Requirements

Release builds target Ubuntu 24.04 x86_64 and have also been tested on Ubuntu 26.04. Jot bundles the patched QScintilla library. It uses your system's Qt 6.4 or newer, Qt SVG and platform plugins, OpenSSL 3, PCRE2 and desktop fonts. Comparing tabs requires GNU diffutils. If those libraries are missing, install them once before running the installer.

```bash
# Ubuntu 24.04
sudo apt install libqt6widgets6t64 libqt6network6t64 libqt6svg6 libssl3t64 libpcre2-8-0 diffutils qt6-qpa-plugins qt6-wayland

# Ubuntu 26.04
sudo apt install libqt6widgets6 libqt6network6 qt6-svg-plugins libssl3t64 libpcre2-8-0 diffutils qt6-qpa-plugins qt6-wayland
```

For other distributions or architectures, see [building from source](docs/BUILD.md).

## Editing

**Menus and command palette · in development for 0.1.1**

In an empty draft, start typing or click **Abrir arquivo** to open a file or **Paleta de comandos** to run a command. The **Exibir** menu groups folder visibility, line wrapping and font size.

Right-click a tab to close it or rename a draft. When renaming, press Enter to confirm or Esc to cancel. A draft name stays in the session. Press Ctrl+S to save to disk.

Press `Ctrl+Shift+P` or choose **Paleta de comandos…** from the menu. Search by shortcut or by name in Portuguese. Accents and word order are optional. Try `duplicadas linhas`, `formatar json`, `4 espacos` or `diff` with another tab open.

Use ↑ and ↓ to choose a command, Enter to run it or Esc to return to the editor or search field. You can also click a result. The palette preserves your selection for commands that act on part of the document.

| Action | Shortcut |
| --- | --- |
| New draft, rename draft | Ctrl+N, F2 |
| Open, save, save as | Ctrl+O, Ctrl+S, Ctrl+Shift+S |
| Switch tabs, close tab | Ctrl+Tab, Ctrl+W |
| Quit and keep the session | Ctrl+Q |
| Toggle current folder, wrap lines | Ctrl+B, Alt+Z |
| Search, next match, previous match | Ctrl+F, F3, Shift+F3 |
| Replace, go to line | Ctrl+H, Ctrl+G |
| Copy selection or entire line when nothing is selected | Ctrl+C |
| Duplicate line or selection | Ctrl+Shift+D |
| Move lines | Alt+↑/↓ |
| Select the next occurrence | Ctrl+D |
| Add or remove a cursor | Ctrl+click or Alt+click |
| Select a column | Ctrl+drag, Alt+drag or Alt+Shift+↑/↓ |
| Select characters or words at every cursor | Shift+←/→ or Ctrl+Shift+←/→ |
| Return to one cursor | Esc |
| Format JSON, XML, HTML or Python (Ruff) | Ctrl+Shift+F |

To quote the first word on several lines, start at the first column, extend down with Alt+Shift+↓, press Ctrl+Shift+→ and type a double quote. Each selection ends at its own word boundary. Quotes, backticks and opening brackets wrap the selected text.

Ctrl+B follows the active file’s folder. Click to open a file or enter a directory. Backspace goes up a level while the list has focus. Click the folder name to choose a different directory. Drag the divider to resize the sidebar. Each tab remembers its visibility. Closing the active tab onto a draft hides the sidebar. Ctrl+B brings back the last folder.

Ctrl+G opens a line number field above the text. Enter jumps to the line and Esc cancels.

Choose **2 espaços** or **4 espaços** in the status bar. The setting is saved per tab and affects subsequent indentation and formatting. It leaves existing text untouched. Python, C++ and SQL default to 4 spaces, other languages to 2.

Ctrl+H opens search and replace. Enter finds the next match, Shift+Enter goes back and Tab moves to the replacement field. Enter there replaces a selected match and advances. **Todas** replaces all matches in the active tab. Toggle **Aa** for case sensitivity and `.*` for PCRE2 regular expressions. For example, replace `order-(\d+)` with `#$1`.

Ctrl+Shift+F formats a selection or the document. For ambiguous fragments, use **Formatar como** to choose JSON, XML or HTML. Choose a syntax highlighter from the status bar. The markup formatter preserves mixed text and preformatted blocks. It can leave regions unchanged or reject HTML with omitted end tags. Check the result if whitespace between elements matters.

For Python, Ctrl+Shift+F calls the optional **Ruff** executable from your PATH or `~/.local/bin`. You can also choose **Formatar como → Python (Ruff)** for a draft. Ruff reads the entire buffer (up to 8 MiB) through stdin and may extend a selection to cover a complete statement. Ctrl+Z undoes the change. Ctrl+S writes it to disk. Files use the project configuration and drafts use Ruff’s isolated mode. An explicit indentation choice in the status bar overrides project indentation.

**Linhas** sorts lines in UTF-8 byte order, reverses them, keeps the first copy of each line, removes blank lines or trims trailing whitespace. It acts on whole selected lines or the active document and normalizes mixed line endings to the first one found. Ctrl+Z undoes a transformation in one step.

Choose **Comparar com…** and select another open tab. Its text appears on the left and the active tab on the right, including unsaved edits. Edits within a line are highlighted individually. Large comparisons may group nearby edits to bound the cost. F7 and Shift+F7 move between changes in this read-only snapshot. Esc closes it.

## Drafts and current limits

Closing the window saves the session. Closing a tab asks before discarding pending edits. Jot keeps **unencrypted** recovery copies in `$XDG_STATE_HOME/jot/session` (normally `~/.local/state/jot/session`). It schedules background saves every 900 ms while editing. A crash can lose recent edits. Only an explicit save writes changes back to the original file.

Jot checks open files for external changes in the background once a second. Choose **Recarregar** to reload from disk or **Manter na aba** to keep the local copy in your session. Reloading asks before discarding edits. If the file disappears, **Salvar como…** lets you save elsewhere. Saving over a different version requires confirmation.

Jot currently accepts UTF-8 files up to 256 MiB. Automatic highlighting is disabled for newly opened files above 8 MiB. Formatting accepts up to 8 MiB at a time with 32 MiB of output. Markup is limited to 500,000 elements and 1,000 levels. Line operations handle up to 2 million lines at a time. Replace all accepts up to 32 MiB and replacement output is limited to 64 MiB. Comparison allows 8 MiB and 100,000 lines per tab, with a 10-second timeout for GNU diff. Line ending changes count as differences. Extremely long lines and large selections can use significant memory. The [build guide](docs/BUILD.md) includes tests, architecture notes and planned work.

## License

Copyright © 2026 Rafael Bergamin. Licensed under [GNU GPL version 3 only](LICENSE), without warranty. See [third-party notices](THIRD_PARTY.md).
