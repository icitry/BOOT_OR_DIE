#!/usr/bin/env bash
set -euo pipefail

project_root=$(cd -- "$(dirname -- "$0")/.." && pwd)
edk2_dir=${EDK2_DIR:-$project_root/.deps/edk2}
asset_venv=${ASSET_VENV:-$project_root/.deps/assets-venv}

readonly EDK2_TAG=edk2-stable202411
readonly EDK2_REVISION=0f3867fa6ef0553e26c42f7d71ff6bdb98429742

check_tools() {
    local tool

    for tool in git gcc g++ make nasm python3; do
        if ! command -v "$tool" >/dev/null; then
            printf 'Missing %s. Install the build dependencies in README.md.\n' "$tool" >&2
            exit 1
        fi
    done
}

prepare_edk2() {
    if [[ ! -d "$edk2_dir/.git" ]]; then
        mkdir -p "$(dirname "$edk2_dir")"
        git clone --branch "$EDK2_TAG" --depth 1 \
            https://github.com/tianocore/edk2.git "$edk2_dir"
    fi

    if [[ $(git -C "$edk2_dir" rev-parse HEAD) != "$EDK2_REVISION" ]]; then
        printf 'EDK II revision mismatch. Expected %s.\n' "$EDK2_REVISION" >&2
        exit 1
    fi

    git -C "$edk2_dir" submodule update --init --recursive --depth 1
    make -C "$edk2_dir/BaseTools" -j"$(nproc)" Source/C Source/Python PYTHON_COMMAND=python3

    printf 'EDK II ready at %s\n' "$edk2_dir"
}

install_asset_dependencies() {
    if [[ ! -x "$asset_venv/bin/python" ]]; then
        python3 -m venv "$asset_venv"
    fi

    "$asset_venv/bin/python" -m pip install --disable-pip-version-check \
        -r "$project_root/requirements-assets.txt"
}

main() {
    check_tools
    prepare_edk2
    install_asset_dependencies
}

main
