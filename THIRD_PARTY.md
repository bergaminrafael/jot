# Licensing and third-party components

Jot is distributed under the GNU General Public License version 3 only
(SPDX identifier GPL-3.0-only). See [LICENSE](LICENSE) for the terms and
warranty disclaimer.

## Included in the Linux release

- **QScintilla 2.14.1**, copyright Riverbank Computing Limited and contributors,
  GPL-3.0-only. See the [upstream project](https://www.riverbankcomputing.com/software/qscintilla/intro)
  and the [Debian source archive](https://deb.debian.org/debian/pool/main/q/qscintilla2/qscintilla2_2.14.1+dfsg.orig.tar.xz).
  On 2026-12-11 the Jot project modified the calculation of accessible
  character positions and skipped notifications when accessibility is inactive.
  On 2026-12-12 Jot optimized cursor position calculations for long
  fixed-pitch printable ASCII runs in the Qt renderer.
  The [patch](tools/qsci-offsets.patch) retains the upstream file header.
  The build omits the unused printer wrapper.
- **Scintilla and its lexers**, included with QScintilla. Copyright Neil
  Hodgson and individual contributors. The [Scintilla license](docs/SCINTILLA-LICENSE.txt)
  and the individual source file notices apply.

Each published release provides a matching source archive with Jot,
the unmodified QScintilla archive (including Scintilla and its copyright
notices), the patch, and the build and installation scripts. Extract it
and follow the build instructions in the README.

## Provided by the system

- Qt 6 Core, Gui, Widgets, Network, Concurrent and platform plugins, under
  the applicable [Qt open source licenses](https://www.qt.io/development/open-source-lgpl-obligations).
  Qt Test is used only for testing.
- [OpenSSL 3](https://openssl-library.org/source/license/), Apache-2.0.
- PCRE2 (8-bit library) for UTF-8 search and replacement.
- Optional Ruff executable for Python formatting, installed separately.
- GNU diffutils for comparing tabs. Jot runs the system diff executable.
- The interface uses the user's installed fonts. No font files are distributed.
