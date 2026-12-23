#!/usr/bin/env bash
set -euo pipefail

project_root=$(cd -- "$(dirname -- "$0")/.." && pwd)
edk2_dir=${EDK2_DIR:-$project_root/.deps/edk2}
asset_venv=${ASSET_VENV:-$project_root/.deps/assets-venv}
asset_python=${ASSET_PYTHON:-$asset_venv/bin/python}
dist_dir=${DIST_DIR:-$project_root/dist}
configuration=${1:-RELEASE}

readonly EDK2_REVISION=0f3867fa6ef0553e26c42f7d71ff6bdb98429742

check_dependencies() {
    if [[ "$configuration" != DEBUG && "$configuration" != RELEASE ]]; then
        printf 'Build configuration must be DEBUG or RELEASE.\n' >&2
        exit 1
    fi

    local tool

    for tool in git python3 truncate mkfs.vfat mmd mcopy xorriso sha256sum; do
        if ! command -v "$tool" >/dev/null; then
            printf 'Missing %s. Install the build dependencies in README.md.\n' "$tool" >&2
            exit 1
        fi
    done

    if [[ ! -d "$edk2_dir/.git" ]] ||
        [[ $(git -C "$edk2_dir" rev-parse HEAD) != "$EDK2_REVISION" ]]; then
        printf 'EDK II is missing or has the wrong revision. Run scripts/bootstrap.sh.\n' >&2
        exit 1
    fi

    if [[ ! -x "$asset_python" ]]; then
        printf 'Asset dependencies are missing. Run scripts/bootstrap.sh.\n' >&2
        exit 1
    fi
}

compile_game() {
    "$asset_python" "$project_root/scripts/convert-assets.py"

    (
        export EDK2_DIR="$edk2_dir"
        export WORKSPACE="$edk2_dir"
        export PACKAGES_PATH="$project_root:$edk2_dir"
        export PYTHON_COMMAND=python3

        cd "$edk2_dir"

        set +u
        source edksetup.sh BaseTools >/dev/null
        set -u

        build -p "$project_root/BootOrDie.dsc" -a X64 -b "$configuration" -t GCC5 -n "$(nproc)"
    )
}

create_boot_media() {
    local executable="$edk2_dir/Build/BootOrDie/${configuration}_GCC5/X64/BootOrDie.efi"
    local boot_image="$staging/boot.img"

    cp "$executable" "$staging/BootOrDie.efi"

    truncate -s 64M "$boot_image"
    mkfs.vfat -F 32 -n BOOTORDIE "$boot_image" >/dev/null
    mmd -i "$boot_image" ::/EFI ::/EFI/BOOT
    mcopy -i "$boot_image" "$staging/BootOrDie.efi" ::/EFI/BOOT/BOOTX64.EFI

    xorriso -as mkisofs -quiet -V BOOT_OR_DIE -e boot.img -no-emul-boot \
        -o "$staging/BootOrDie.iso" -graft-points "boot.img=$boot_image"
}

package_release() {
    (
        cd "$staging"

        cp "$edk2_dir/License.txt" EDK-II-LICENSE.txt
        python3 -m zipfile -c BootOrDie-x64.zip \
            BootOrDie.iso BootOrDie.efi "$project_root/LICENSE" EDK-II-LICENSE.txt

        sha256sum BootOrDie-x64.zip > BootOrDie-x64.zip.sha256
    )
}

publish_build() {
    if ! mv -f -- "$staging/BootOrDie.iso" "$dist_dir/BootOrDie.iso"; then
        printf 'Cannot replace the ISO. Eject it from VirtualBox or set DIST_DIR.\n' >&2
        exit 1
    fi

    mv -f -- "$staging/BootOrDie.efi" "$dist_dir/BootOrDie.efi"
    printf 'Built %s\n' "$dist_dir/BootOrDie.efi" "$dist_dir/BootOrDie.iso"

    if [[ "$configuration" == RELEASE ]]; then
        mv -f -- "$staging/BootOrDie-x64.zip" "$staging/BootOrDie-x64.zip.sha256" "$dist_dir/"
        printf 'Built %s\n' "$dist_dir/BootOrDie-x64.zip" "$dist_dir/BootOrDie-x64.zip.sha256"
    fi
}

cleanup() {
    rm -f -- "$staging/boot.img" "$staging/BootOrDie.efi" "$staging/BootOrDie.iso" \
        "$staging/BootOrDie-x64.zip" "$staging/BootOrDie-x64.zip.sha256" \
        "$staging/EDK-II-LICENSE.txt"
    rmdir -- "$staging"
}

main() {
    check_dependencies

    mkdir -p "$dist_dir"
    dist_dir=$(cd -- "$dist_dir" && pwd)
    edk2_dir=$(cd -- "$edk2_dir" && pwd)

    compile_game

    staging=$(mktemp -d "$dist_dir/.build.XXXXXX")
    trap cleanup EXIT

    create_boot_media

    if [[ "$configuration" == RELEASE ]]; then
        package_release
    fi

    publish_build
}

main
