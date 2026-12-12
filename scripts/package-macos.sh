#!/bin/zsh -f
# Package an existing Homebrew-linked CMake build for local use on macOS.
# Usage: scripts/package-macos.sh [build-directory]
# Ad-hoc signatures are local only. This does not notarize or publish a release.
set -euo pipefail

fail() {
    print -u2 -- "$*"
    exit 1
}

[[ $(uname -s) == Darwin ]] || fail "Run this script on macOS."
root=${0:A:h:h}
build=${1:-$root/build}
build=${build:A}
input=$build/Snakecraft.app
[[ -x $input/Contents/MacOS/Snakecraft ]] || fail "Build snakecraft_app in $build first."
prefix=$(brew --prefix)
out=$build/portable
mkdir -p "$out"
# Stage outside cloud-synced folders, which can add Finder metadata mid-signing.
stage=$(mktemp -d "${TMPDIR:-/tmp}/snakecraft.XXXXXX")
trap 'rm -rf -- "$stage"' EXIT

app=$stage/Snakecraft.app
exe=$app/Contents/MacOS/Snakecraft
libs=$app/Contents/Frameworks
licenses=$app/Contents/Resources/Licenses
ditto --norsrc --noextattr "$input" "$app"
mkdir -p "$libs" "$licenses"
cp "$root/LICENSE" "$licenses/Snakecraft.txt"
[[ ! -f $root/assets/OFL.txt ]] || cp "$root/assets/OFL.txt" "$licenses/Font-OFL.txt"

# Keep the installed notices and exact source references with the local build.
copy_notices() {
    local keg=$1 package=${1:h:t} folder=$licenses/${1:h:t}-${1:t}
    [[ ! -d $folder ]] || return 0
    mkdir "$folder"
    local files=( "$keg"/(LICENSE*|COPYING*|NOTICE*|LGPL*|AUTHORS*|sbom.spdx.json)(N.) )
    (( ${#files} )) || fail "No package metadata found for $package"
    cp "${files[@]}" "$folder/"
    case "$package" in
        freetype)
            print 'Portions of this software are copyright © The FreeType Project (www.freetype.org). All rights reserved.' > "$folder/Credit.txt"
            ;;
        jpeg-turbo)
            print 'This software is based in part on the work of the Independent JPEG Group.' > "$folder/Credit.txt"
            cp "$keg/share/doc/libjpeg-turbo/README.ijg" "$folder/"
            ;;
        gettext)
            # Only the LGPL libintl runtime is used, not the gettext tools.
            cp "$prefix"/opt/glib/LGPL* "$folder/"
            ;;
    esac
}

# Map bundle paths to original paths so sibling @rpath references can be
# resolved even after the libraries have been copied into a flat directory.
typeset -A origins
typeset -a pending
origins[$exe]=$exe
pending=("$exe")

include_library() {
    local src=$1 dest=$libs/${1:t} real=${1:A}
    [[ -f $real && $real == "$prefix"/Cellar/*/lib/*.dylib ]] || fail "Cannot bundle $src"
    if [[ -n ${origins[$dest]-} ]]; then
        [[ ${origins[$dest]} == $real ]] || fail "Conflicting libraries named ${1:t}"
        return 0
    fi

    origins[$dest]=$real
    pending+=("$dest")
    cp "$real" "$dest"
    chmod u+w "$dest"
    copy_notices "${real:h:h}"

    # SDL2-compat opens SDL3 using dlopen, which is invisible to otool -L.
    if [[ ${real:h:h:h:t} == sdl2-compat ]]; then
        include_library "$prefix/opt/sdl3/lib/libSDL3.dylib"
    fi
}

while (( ${#pending} )); do
    file=$pending[1]
    shift pending
    original=${origins[$file]}
    changes=()
    skip=1
    if [[ $file != $exe ]]; then
        skip=2 # The first entry for a dylib is its own install name.
        changes+=(-id "@rpath/${file:t}")
    fi

    linked=$(otool -L "$file" | awk -v skip="$skip" 'NR > skip {sub(/^\t/, ""); sub(/ \(compatibility version.*/, ""); print}')
    for dep in "${(@f)linked}"; do
        case "$dep" in
            /usr/lib/*|/System/Library/*) continue ;;
            @rpath/*|@loader_path/*)
                src=${original:h}/${dep:t}
                [[ -f $src ]] || src=$prefix/lib/${dep:t}
                ;;
            *) src=$dep ;;
        esac
        include_library "$src"
        changes+=(-change "$dep" "@loader_path/../Frameworks/${dep:t}")
    done

    if codesign --display "$file" 2>/dev/null; then
        codesign --remove-signature "$file"
    fi
    install_name_tool "${changes[@]}" "$file"
    if [[ $file != $exe ]]; then
        codesign --sign - --timestamp=none "$file"
    fi
done

codesign --force --sign - --timestamp=none "$app"
codesign --verify --deep --strict "$app"
ditto -c -k --noextattr --keepParent "$app" "$stage/Snakecraft.zip"

# Replace previous artifacts only after a successful build and verification.
[[ ! -e $out/Snakecraft.app ]] || mv "$out/Snakecraft.app" "$stage/previous.app"
mv "$app" "$out/"
mv -f "$stage/Snakecraft.zip" "$out/"
codesign --verify --deep "$out/Snakecraft.app"
print "Packaged $out/Snakecraft.app and $out/Snakecraft.zip"
