#!/usr/bin/env bash
set -euo pipefail

readonly APP_NAME="femme-roomba"
readonly INSTALL_BIN="/usr/local/bin/${APP_NAME}"
readonly INSTALL_ASSET_DIR="/usr/local/share/${APP_NAME}"
readonly INSTALL_ASSET="${INSTALL_ASSET_DIR}/femmeslide.gif"
readonly SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
readonly BUILD_DIR="${SCRIPT_DIR}/build"

readonly REQUIRED_PACKAGES=(
    gcc
    cmake
    ninja
    pkgconf
    gtk4
    gtk4-layer-shell
    cairo
    gdk-pixbuf2
    glib2
)

info()  { printf '[info] %s\n' "$*"; }
warn()  { printf '[warn] %s\n' "$*" >&2; }
error() { printf '[error] %s\n' "$*" >&2; }

check_arch_pacman() {
    if ! command -v pacman >/dev/null 2>&1; then
        error "pacman not found. This installer supports Arch Linux and pacman-based distributions only."
        exit 1
    fi

    if [[ -r /etc/os-release ]]; then
        # shellcheck source=/dev/null
        source /etc/os-release
        local id_val="${ID:-}"
        local id_like_val="${ID_LIKE:-}"
        if [[ "${id_val}" != "arch" && " ${id_like_val} " != *" arch "* ]]; then
            warn "Detected OS '${PRETTY_NAME:-${id_val}}'; continuing because pacman is available."
        else
            info "Detected Arch-based distribution: ${PRETTY_NAME:-${id_val}}"
        fi
    fi
}

setup_privilege_cmd() {
    if [[ "${EUID}" -eq 0 ]]; then
        SUDO=()
    elif command -v sudo >/dev/null 2>&1; then
        info "Elevated privileges are required for pacman and /usr/local installation (sudo will be used)."
        SUDO=(sudo)
    else
        error "Root privileges or sudo are required to install dependencies and files into /usr/local."
        exit 1
    fi
}

install_dependencies() {
    info "Installing required dependencies via pacman --needed (no full system upgrade)..."
    "${SUDO[@]}" pacman -S --needed --noconfirm "${REQUIRED_PACKAGES[@]}"
}

build_project() {
    info "Configuring CMake + Ninja build (Release)..."
    cmake -S "${SCRIPT_DIR}" -B "${BUILD_DIR}" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr/local

    info "Compiling ${APP_NAME}..."
    cmake --build "${BUILD_DIR}" --parallel
}

install_files() {
    local built_bin="${BUILD_DIR}/${APP_NAME}"
    local src_asset="${SCRIPT_DIR}/assets/femmeslide.gif"

    if [[ ! -x "${built_bin}" ]]; then
        error "Built executable not found: ${built_bin}"
        exit 1
    fi

    if [[ ! -f "${src_asset}" ]]; then
        error "Default sprite asset not found: ${src_asset}"
        exit 1
    fi

    info "Installing executable to ${INSTALL_BIN}..."
    "${SUDO[@]}" install -Dm755 "${built_bin}" "${INSTALL_BIN}"

    info "Installing default asset to ${INSTALL_ASSET}..."
    "${SUDO[@]}" install -Dm644 "${src_asset}" "${INSTALL_ASSET}"
}

print_summary() {
    cat << EOF

Installation complete.
  Executable : ${INSTALL_BIN}
  Asset      : ${INSTALL_ASSET}

Quick start:
  ${APP_NAME} --image ${INSTALL_ASSET} --flip

Common options:
  ${APP_NAME} --image /path/to/sprite.gif --flip --height 140 --speed 40 --layer overlay --margin-bottom 0
  ${APP_NAME} --help
  ${APP_NAME} --version

Optional animated WebP support:
  sudo pacman -S --needed webp-pixbuf-loader

Note: No Niri, iNiR, GTK, or desktop configuration files were modified.
See ${SCRIPT_DIR}/README.md for optional Niri and iNiR integration snippets.
EOF
}

main() {
    check_arch_pacman
    setup_privilege_cmd
    install_dependencies
    build_project
    install_files
    print_summary
}

main "$@"
