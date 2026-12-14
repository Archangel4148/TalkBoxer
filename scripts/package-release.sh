#!/usr/bin/env bash
# Pack the three programs from a finished Release build.
# CI sets RUNNER_OS, GITHUB_REF_TYPE, GITHUB_REF_NAME, and GITHUB_SHA.
# BUILD_DIR defaults to build. A local Windows tree can pass build-ui.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

build_root="${BUILD_DIR:-build}"
if [[ ! -d "$build_root" ]]; then
    echo "No build directory at $build_root" >&2
    exit 1
fi

find_built() {
    local name="$1"
    local found preferred
    found="$(find "$build_root" -type f -name "$name" ! -path '*/CMakeFiles/*' | sort)"
    if [[ -z "$found" ]]; then
        echo "Missing $name under $build_root" >&2
        exit 1
    fi
    preferred="$(printf '%s\n' "$found" | grep '/Release/' | head -n 1 || true)"
    if [[ -n "$preferred" ]]; then
        printf '%s\n' "$preferred"
        return
    fi
    printf '%s\n' "$found" | head -n 1
}

os="${RUNNER_OS:-}"
if [[ -z "$os" ]]; then
    case "$(uname -s)" in
        Linux) os=Linux ;;
        MINGW*|MSYS*|CYGWIN*) os=Windows ;;
        *)
            echo "This script packages Linux and Windows builds." >&2
            exit 1
            ;;
    esac
fi

if [[ "$os" == "Windows" ]]; then
    ui="$(find_built talkbox-ui.exe)"
    bridge="$(find_built talkbox.exe)"
    decode="$(find_built talkbox-decode.exe)"
    archive_suffix="windows-x64.zip"
else
    ui="$(find_built talkbox-ui)"
    bridge="$(find_built talkbox)"
    decode="$(find_built talkbox-decode)"
    archive_suffix="linux-x64.tar.gz"
fi

log="$(mktemp)"
if ! "$decode" tests/data/sample_session.bin >"$log" 2>&1; then
    cat "$log" >&2
    exit 1
fi
cat "$log"
grep -q "messages=4 dropped=0 resyncs=0 bytes=12" "$log"

if [[ "$os" == "Linux" ]]; then
    ldd "$ui"
    if ldd "$ui" | grep -q "not found"; then
        echo "talkbox-ui is missing a shared library" >&2
        exit 1
    fi
fi

if [[ "${GITHUB_REF_TYPE:-}" == "tag" ]]; then
    version="${GITHUB_REF_NAME#v}"
elif [[ -n "${GITHUB_SHA:-}" ]]; then
    version="$(printf '%.7s' "$GITHUB_SHA")"
else
    version="local"
fi

# One folder on extract. The window program carries the version. The two
# console programs sit in Console.
folder="TalkBoxer v${version}"
stage="$(mktemp -d)"
trap 'rm -rf "$stage" "$log"' EXIT
mkdir -p "$stage/$folder/Console"
if [[ "$os" == "Windows" ]]; then
    cp "$ui" "$stage/$folder/${folder}.exe"
    cp "$bridge" "$decode" "$stage/$folder/Console/"
else
    cp "$ui" "$stage/$folder/$folder"
    cp "$bridge" "$decode" "$stage/$folder/Console/"
    chmod 755 "$stage/$folder/$folder" "$stage/$folder/Console/talkbox" "$stage/$folder/Console/talkbox-decode"
fi
archive="TalkBoxer-${version}-${archive_suffix}"
rm -f "$archive"

if [[ "$os" == "Windows" ]]; then
    win_folder="$(cygpath -w "$stage/$folder")"
    win_archive="$(cygpath -w "$root/$archive")"
    powershell.exe -NoProfile -Command "Compress-Archive -Force -Path '${win_folder}' -DestinationPath '${win_archive}'"
else
    tar -C "$stage" -czf "$archive" "$folder"
fi

if [[ ! -f "$archive" ]]; then
    echo "Archive was not written: $archive" >&2
    exit 1
fi
echo "Packed $archive"
