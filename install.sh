#!/usr/bin/env bash
# Install or update Jot for this user. Run with --uninstall to keep drafts.
# All work starts in the last line, after Bash has read the complete function.
install_jot() (
    set -euo pipefail
    die() { printf 'Jot: %s\n' "$*" >&2; exit 1; }
    [[ $HOME == /* && $HOME != / ]] || die "Expected an absolute HOME."
    local root="$HOME/.local/opt/jot" bin="$HOME/.local/bin/jot"
    local desktop="${XDG_DATA_HOME:-$HOME/.local/share}/applications/jot.desktop"
    local app='share/applications/jot.desktop' current='' release=latest
    local repo="${JOT_REPO:-bergaminrafael/jot}" asset=jot-linux-x86_64.tar.gz
    local tmp url checksum target version path escaped line local_dir=""

    case "${1:-}" in
        '') ;;
        --version) [[ $# == 2 && $2 =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "Expected --version vX.Y.Z"
                   release=$2 ;;
        --local) [[ $# == 1 && -f ${BASH_SOURCE[0]:-} ]] || die "Use bash /path/to/install.sh --local"
                 local_dir=$(dirname "$(realpath "${BASH_SOURCE[0]}")") ;;
        --uninstall) [[ $# == 1 ]] || die "Expected --uninstall" ;;
        *) die "Usage: bash install.sh [--version vX.Y.Z | --local | --uninstall]" ;;
    esac
    [[ $desktop == /* ]] || die "Expected an absolute XDG_DATA_HOME."
    [[ ! -L $root ]] || die "Refusing to use a symlink as the install directory."
    if [[ -e $root/current || -L $root/current ]]; then
        current=$(readlink "$root/current") || die "Unmanaged install directory."
        [[ $current =~ ^release-[0-9a-f]{64}$ && -f $root/$current/.jot-install ]] ||
            die "Unrecognized installation at $root."
    fi
    check_link() {
        if [[ -e $1 || -L $1 ]]; then
            [[ -L $1 && $(readlink "$1") == "$2" ]] || die "Refusing to replace $1"
        fi
    }
    check_link "$bin" "$root/current/bin/jot"
    check_link "$desktop" "$root/current/$app"
    if [[ ${1:-} == --uninstall ]]; then
        [[ -n $current ]] || die "No managed installation found."
        rm -f -- "$bin" "$desktop" "$root/current"
        rm -rf -- "${root:?}/${current:?}"
        rmdir "$root" 2>/dev/null || true
        echo "Jot removed. Session and drafts preserved."
        exit 0
    fi

    [[ $(uname -sm) == "Linux x86_64" ]] || die "The release requires Linux x86_64."
    [[ $repo =~ ^[A-Za-z0-9_-]+/[A-Za-z0-9_.-]+$ ]] || die "Invalid JOT_REPO."
    for path in tar sha256sum awk mktemp; do
        command -v "$path" >/dev/null || die "Missing command: $path"
    done
    url="https://github.com/$repo/releases"
    if [[ $release == latest ]]; then url+=/latest/download; else url+="/download/$release"; fi
    mkdir -p "$root"
    tmp=$(mktemp -d "$root/.install.XXXXXXXX")
    trap 'rm -rf -- "$tmp"' EXIT
    fetch() {
        if [[ -n $local_dir ]]; then
            cp -- "$local_dir/$1" "$tmp/$1"
            return
        fi
        command -v curl >/dev/null || die "Missing command: curl"
        curl --proto '=https' --proto-redir '=https' -fsSL --retry 3 \
            --connect-timeout 15 --max-time 180 "$url/$1" -o "$tmp/$1" ||
            die "Could not download $url/$1. Check that the release exists."
    }
    fetch SHA256SUMS
    checksum=$(awk -v name="$asset" '$2 == name {print $1}' "$tmp/SHA256SUMS")
    [[ $checksum =~ ^[0-9a-f]{64}$ ]] || die "Missing or invalid SHA-256 for $asset."
    fetch "$asset"
    (cd "$tmp" && printf '%s  %s\n' "$checksum" "$asset" | sha256sum -c -) ||
        die "Download failed verification. The current installation is unchanged."
    tar -xzf "$tmp/$asset" --no-same-owner --no-same-permissions -C "$tmp" \
        jot/bin/jot jot/lib/libqscintilla2_qt6.so.15 "jot/$app" \
        jot/share/icons/hicolor/scalable/apps/jot.svg jot/share/doc/jot
    for path in bin/jot lib/libqscintilla2_qt6.so.15 "$app" share/icons/hicolor/scalable/apps/jot.svg; do
        [[ -f $tmp/jot/$path && ! -L $tmp/jot/$path ]] || die "Invalid package."
    done
    local deps="" plugins=/usr/lib/x86_64-linux-gnu/qt6/plugins
    if [[ -f /etc/os-release ]]; then
        # shellcheck source=/dev/null
        case $(. /etc/os-release && echo "${ID:-}-${VERSION_ID:-}") in
            ubuntu-24.04) deps="libqt6widgets6t64 libqt6network6t64 libqt6svg6" ;;
            ubuntu-26.04) deps="libqt6widgets6 libqt6network6 qt6-svg-plugins" ;;
        esac
    fi
    plugins_available() {
        [[ -n $deps ]] || return 0
        [[ -f $plugins/imageformats/libqsvg.so ]] || return 1
        [[ -z ${WAYLAND_DISPLAY:-} || -f $plugins/platforms/libqwayland.so ||
           -f $plugins/platforms/libqwayland-generic.so ]]
    }
    if ! plugins_available || ! version=$(QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME='' \
        QT_QPA_PLATFORMTHEME_QT6='' "$tmp/jot/bin/jot" --version); then
        if [[ -n $deps ]]; then
            die "Install the runtime first: sudo apt install $deps libssl3t64 libpcre2-8-0 qt6-qpa-plugins qt6-wayland"
        fi
        die "Missing runtime libraries. See https://github.com/$repo#requirements"
    fi
    [[ $version =~ ^jot\ [0-9]+\.[0-9]+\.[0-9]+$ ]] || die "Invalid Jot version."
    [[ $release == latest || $release == "v${version#jot }" ]] || die "Version mismatch."

    # A desktop session may have a different PATH than the user's shell.
    escaped=${bin//\\/\\\\}
    escaped=${escaped//\"/\\\"}
    escaped=${escaped//\$/\\\$}
    escaped=${escaped//\`/\\\`}
    escaped=${escaped//%/%%}
    escaped=${escaped//\\/\\\\}
    while IFS= read -r line; do
        case $line in
            Exec=*) printf 'Exec="%s" -- %%F\n' "$escaped" ;;
            Icon=*) printf 'Icon=%s/current/share/icons/hicolor/scalable/apps/jot.svg\n' "$root" ;;
            *) printf '%s\n' "$line" ;;
        esac
    done < "$tmp/jot/$app" > "$tmp/desktop"
    mv "$tmp/desktop" "$tmp/jot/$app"
    mkdir -p "$(dirname "$bin")" "$(dirname "$desktop")"
    target="release-$checksum"
    if [[ $current != "$target" ]]; then
        touch "$tmp/jot/.jot-install"
        mv -T "$tmp/jot" "$root/$target"
    fi
    [[ -L $bin ]] || ln -s "$root/current/bin/jot" "$bin"
    [[ -L $desktop ]] || ln -s "$root/current/$app" "$desktop"
    ln -s "$target" "$tmp/current"
    mv -Tf "$tmp/current" "$root/current"
    if [[ -n $current && $current != "$target" ]]; then rm -rf -- "${root:?}/${current:?}"; fi
    printf '%s installed. Run %s or open Jot from the app menu.\n' "$version" "$bin"
    if [[ :$PATH: != *":$HOME/.local/bin:"* ]]; then
        echo 'Add ~/.local/bin to your PATH to run jot from a terminal.'
    fi
)
install_jot "$@"
