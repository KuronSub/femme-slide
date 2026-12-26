#!/usr/bin/env bash
set -euo pipefail

readonly APP_NAME="femme-roomba"
readonly INSTALL_BIN="/usr/local/bin/${APP_NAME}"
readonly INSTALL_ASSET_DIR="/usr/local/share/${APP_NAME}"
readonly INSTALL_ASSET="${INSTALL_ASSET_DIR}/${APP_NAME}.png"

info()  { printf '[info] %s\n' "$*"; }
error() { printf '[error] %s\n' "$*" >&2; }

setup_privilege_cmd() {
    if [[ "${EUID}" -eq 0 ]]; then
        SUDO=()
    elif command -v sudo >/dev/null 2>&1; then
        SUDO=(sudo)
    else
        error "Root privileges or sudo are required to remove files from /usr/local."
        exit 1
    fi
}

main() {
    local removed_any=0

    if [[ -e "${INSTALL_BIN}" || -L "${INSTALL_BIN}" ]]; then
        setup_privilege_cmd
        "${SUDO[@]}" rm -f -- "${INSTALL_BIN}"
        info "Removed executable: ${INSTALL_BIN}"
        removed_any=1
    else
        info "Executable not present (skipped): ${INSTALL_BIN}"
    fi

    if [[ -e "${INSTALL_ASSET}" || -L "${INSTALL_ASSET}" ]]; then
        setup_privilege_cmd
        "${SUDO[@]}" rm -f -- "${INSTALL_ASSET}"
        info "Removed default asset: ${INSTALL_ASSET}"
        removed_any=1
    else
        info "Default asset not present (skipped): ${INSTALL_ASSET}"
    fi

    if [[ -d "${INSTALL_ASSET_DIR}" ]]; then
        if [[ -z "$(ls -A -- "${INSTALL_ASSET_DIR}")" ]]; then
            setup_privilege_cmd
            "${SUDO[@]}" rmdir -- "${INSTALL_ASSET_DIR}"
            info "Removed empty directory: ${INSTALL_ASSET_DIR}"
            removed_any=1
        else
            info "Preserved non-empty directory (may contain user-provided images): ${INSTALL_ASSET_DIR}"
        fi
    fi

    if [[ "${removed_any}" -eq 1 ]]; then
        info "Uninstall complete. No user images or desktop configuration files were modified."
    else
        info "Nothing to remove. ${APP_NAME} does not appear to be installed in /usr/local."
    fi
}

main "$@"
