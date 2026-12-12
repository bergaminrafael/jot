#!/usr/bin/env bash
# Run against the exact artifacts destined for a release, without GitHub access.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export HOME="$tmp/home with spaces" XDG_DATA_HOME="$tmp/xdg data" XDG_STATE_HOME="$tmp/state"
export QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME='' QT_QPA_PLATFORMTHEME_QT6=''
export JOT_REPO=example/jot FIXTURES="$tmp/release"
mkdir -p "$HOME" "$tmp/mock" "$FIXTURES" "$XDG_STATE_HOME/jot/session"
printf 'draft\n' > "$XDG_STATE_HOME/jot/session/keep"
(cd dist && sha256sum -c SHA256SUMS)
cp dist/* "$FIXTURES/"
asset=jot-linux-x86_64.tar.gz
cat > "$tmp/mock/curl" <<'MOCK'
#!/usr/bin/env bash
set -eu
while [[ $1 != https://* ]]; do shift; done
[[ $1 == "https://github.com/$JOT_REPO/releases/$EXPECTED_PATH/"* && $2 == -o ]]
cp "$FIXTURES/${1##*/}" "$3"
MOCK
chmod +x "$tmp/mock/curl"
export PATH="$tmp/mock:$PATH" EXPECTED_PATH=latest/download
bin="$HOME/.local/bin/jot"
desktop="$XDG_DATA_HOME/applications/jot.desktop"
root="$HOME/.local/opt/jot"
bash < dist/install.sh
version=$("$bin" --version)
[[ $version =~ ^jot\ [0-9]+\.[0-9]+\.[0-9]+$ ]]
desktop-file-validate "$desktop"
grep -Fqx "Exec=\"$bin\" -- %F" "$desktop"
python3 tests/instance_test.py "$bin"
current=$(readlink "$root/current")

# A failed verification must never replace a working version.
echo corrupt >> "$FIXTURES/$asset"
if bash < dist/install.sh; then echo 'Accepted corrupted archive' >&2; exit 1; fi
[[ $(readlink "$root/current") == "$current" && $("$bin" --version) == "$version" ]]
cp "dist/$asset" "$FIXTURES/"
tag="v${version#jot }"
export EXPECTED_PATH="download/$tag"
bash -s -- --version "$tag" < dist/install.sh
[[ $(readlink "$root/current") == "$current" ]]

# Repackage the same application with a different digest to exercise upgrades.
mkdir "$tmp/repack"
tar -xzf "dist/$asset" -C "$tmp/repack"
echo test >> "$tmp/repack/jot/share/doc/jot/THIRD_PARTY.md"
tar -czf "$FIXTURES/$asset" -C "$tmp/repack" jot
(cd "$FIXTURES" && sha256sum "$asset" > SHA256SUMS)
export EXPECTED_PATH=latest/download
bash < dist/install.sh
[[ $(readlink "$root/current") != "$current" && $("$bin" --version) == "$version" ]]
bash -s -- --uninstall < dist/install.sh
[[ ! -L $bin && ! -L $desktop && ! -e $root ]]
bash dist/install.sh --local
[[ $("$bin" --version) == "$version" ]]
bash dist/install.sh --uninstall
grep -qx draft "$XDG_STATE_HOME/jot/session/keep"
echo 'unrelated command' > "$bin"
if bash < dist/install.sh; then echo 'Overwrote another program' >&2; exit 1; fi
grep -qx 'unrelated command' "$bin"
echo 'Installation checks passed.'
