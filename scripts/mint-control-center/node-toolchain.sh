#!/usr/bin/env bash
# User-space Node toolchain. Never run as root; never curl-pipe a script.
set -o pipefail
if [ "$(id -u)" -eq 0 ]; then
    echo 'Do not run the Node toolchain as root.' >&2
    exit 1
fi
mode="${1:-probe}"
shift || true
export NVM_DIR="$HOME/.nvm"

node_ready() {
    command -v node >/dev/null 2>&1 && command -v npm >/dev/null 2>&1 || return 1
    npm --version >/dev/null 2>&1 || return 1
    node -e 'const [a,b]=process.versions.node.split(".").map(Number); process.exit(a>22 || (a===22 && b>=12) ? 0 : 1)' || return 1
}
verify_nvm() {
    [ ! -L "$NVM_DIR" ] && [ -f "$NVM_DIR/nvm.sh" ] && [ ! -L "$NVM_DIR/nvm.sh" ] && [ -d "$NVM_DIR/.git" ] || {
        echo 'Existing nvm directory is not the supported Git installation; it will not be overwritten.' >&2
        return 1
    }
    local remote tag dirty
    remote="$(git -C "$NVM_DIR" config --get remote.origin.url)" || return 1
    case "$remote" in
        https://github.com/nvm-sh/nvm.git|https://github.com/nvm-sh/nvm) ;;
        *) echo 'Unrecognized nvm remote; refusing to source its script.' >&2; return 1 ;;
    esac
    tag="$(git -C "$NVM_DIR" describe --tags --exact-match 2>/dev/null)" || return 1
    [ "$tag" = 'v0.41.0' ] || { echo 'Existing nvm tag differs from v0.41.0; review it manually. No update performed.' >&2; return 1; }
    dirty="$(git -C "$NVM_DIR" status --porcelain --untracked-files=no)" || return 1
    [ -z "$dirty" ] || { echo 'nvm tracked files have modifications; review before sourcing.' >&2; return 1; }
}
load_existing() {
    if node_ready; then return 0; fi
    if [ -e "$NVM_DIR" ]; then
        verify_nvm || return 1
        # This is the explicitly selected local, clean official checkout.
        . "$NVM_DIR/nvm.sh" --no-use || return 1
        nvm use --silent default >/dev/null 2>&1 || true
        node_ready && return 0
    fi
    return 1
}

case "$mode" in
    probe)
        load_existing || { echo 'Node >=22.12 and npm are not ready.' >&2; exit 1; }
        node --version && npm --version
        ;;
    ensure)
        if load_existing; then
            echo 'Suitable existing Node/npm found; no reinstallation.'
            node --version && npm --version
            exit $?
        fi
        if [ -e "$NVM_DIR" ]; then
            verify_nvm || exit 1
        else
            command -v git >/dev/null 2>&1 || { echo 'Install Git first.' >&2; exit 1; }
            git clone --depth 1 --branch v0.41.0 https://github.com/nvm-sh/nvm.git "$NVM_DIR" || exit 1
            verify_nvm || exit 1
        fi
        . "$NVM_DIR/nvm.sh" --no-use || exit 1
        nvm install 22 || exit 1
        nvm alias default 22 || exit 1
        node_ready || { echo 'Node post-install verification failed.' >&2; exit 1; }
        if [ -L "$HOME/.bashrc" ]; then
            echo 'Node installed. bashrc is a symlink; automatic editing skipped.'
        elif ! grep -Fq '# CaffeRiva: load nvm' "$HOME/.bashrc" 2>/dev/null; then
            printf '\n# CaffeRiva: load nvm\nexport NVM_DIR="$HOME/.nvm"\n[ -s "$NVM_DIR/nvm.sh" ] && . "$NVM_DIR/nvm.sh"\n' >> "$HOME/.bashrc" || exit 1
        fi
        node --version && npm --version
        ;;
    npm)
        load_existing || { echo 'Prepare Node/npm first.' >&2; exit 1; }
        [ "$#" -gt 0 ] || { echo 'npm arguments missing.' >&2; exit 1; }
        exec npm "$@"
        ;;
    *) echo 'Supported operations: probe, ensure, npm.' >&2; exit 2 ;;
esac
