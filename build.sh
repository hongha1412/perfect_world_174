#!/usr/bin/env bash
set -Eeuo pipefail
IFS=$'\n\t'

SOURCE_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
PW_ROOT="${PW_ROOT:-/opt/perfectworld}"
BUILD_ROOT="${PW_BUILD_ROOT:-$PW_ROOT/build}"
BUILD_SOURCE="$BUILD_ROOT/source"
RELEASES_ROOT="${PW_RELEASES_ROOT:-$PW_ROOT/releases}"
CURRENT_LINK="${PW_CURRENT_LINK:-$PW_ROOT/current}"
LICENSE_DIR="${PW_LICENSE_DIR:-$PW_ROOT/vendor/licenseclient/vm}"
SERVER_ROOT="${PW_SERVER_ROOT:-$PW_ROOT/server}"
SERVER_BACKUP_ROOT="${PW_SERVER_BACKUP_ROOT:-$PW_ROOT/backup/server}"
DEPLOY_AFTER_BUILD="${PW_DEPLOY_AFTER_BUILD:-1}"
JOBS="${PW_JOBS:-4}"
export PW_ROOT BUILD_ROOT LICENSE_DIR
export LIC_DIR="$LICENSE_DIR"

SERVER_ARTIFACTS=(
    "cgame/gs/gs|gamed/gs"
    "cgame/gs/libtask.so|gamed/libtask.so"
    "cskill/libskill.so|gamed/libskill.so"
    "cnet/gfaction/gfactiond|gfactiond/gfactiond"
    "cnet/gauthd/gauthd|gauthd/gauthd"
    "cnet/uniquenamed/uniquenamed|uniquenamed/uniquenamed"
    "cnet/gamedbd/gamedbd|gamedbd/gamedbd"
    "cnet/gdeliveryd/gdeliveryd|gdeliveryd/gdeliveryd"
    "cnet/glinkd/glinkd|glinkd/glinkd"
    "cnet/gacd/gacd|gacd/gacd"
    "cnet/logservice/logservice|logservice/logservice"
)

log() {
    printf '\n==> %s\n' "$*"
}

die() {
    printf 'ERROR: %s\n' "$*" >&2
    exit 1
}

require_command() {
    command -v "$1" >/dev/null 2>&1 || die "required command not found: $1"
}

assert_under_pw_root() {
    local path
    path="$(realpath -m "$1")"
    case "$path" in
        "$PW_ROOT"/*) ;;
        *) die "refusing to modify path outside $PW_ROOT: $path" ;;
    esac
}

remove_under_pw_root() {
    assert_under_pw_root "$1"
    rm -rf -- "$1"
}

replace_link() {
    local link_path="$1"
    local target="$2"
    assert_under_pw_root "$link_path"
    rm -rf -- "$link_path"
    ln -s "$target" "$link_path"
}

prepare_layout() {
    log "Preparing $PW_ROOT layout"
    mkdir -p "$BUILD_ROOT" "$RELEASES_ROOT" "$PW_ROOT/etc" "$PW_ROOT/data" "$PW_ROOT/log" "$PW_ROOT/run" "$PW_ROOT/backup" "$LICENSE_DIR" "$SERVER_ROOT" "$SERVER_BACKUP_ROOT"
}

sync_source() {
    local staging="$BUILD_ROOT/source.next"
    log "Copying Git worktree into isolated build source"
    remove_under_pw_root "$staging"
    mkdir -p "$staging"

    (
        cd "$SOURCE_ROOT"
        git ls-files -z | tar --null -T - -cf - | tar -C "$staging" -xf -
    )

    remove_under_pw_root "$BUILD_SOURCE"
    mv "$staging" "$BUILD_SOURCE"
}

prepare_license_sdk() {
    local client_source="$BUILD_SOURCE/tools/license-client"
    local staging="$BUILD_ROOT/license-sdk.next"

    if [[ -f "$client_source/licenseclient.cpp" && -f "$client_source/liblicense.h" ]]; then
        log "Building in-tree license client SDK"
        remove_under_pw_root "$staging"
        mkdir -p "$staging" "$LICENSE_DIR"
        make -C "$client_source" PW_SOURCE="$BUILD_SOURCE" OUT_DIR="$staging" clean all check
        cp "$staging/LicenseCli.a" "$LICENSE_DIR/LicenseCli.a"
        cp "$staging/liblicense.h" "$LICENSE_DIR/liblicense.h"
        rm -f "$LICENSE_DIR/FAIL_CLOSED"
        return
    fi

    if [[ -f "$LICENSE_DIR/liblicense.h" && -f "$LICENSE_DIR/LicenseCli.a" ]]; then
        log "Using license SDK from $LICENSE_DIR"
        return
    fi

    log "Building fail-closed license compatibility SDK"
    printf '%s\n' 'WARNING: the proprietary license SDK was not found.' >&2
    printf '%s\n' 'The compatibility SDK permits compilation but LicenseInterfaces::Init fails closed.' >&2
    make -C "$BUILD_SOURCE/tools/license-fallback" OUT_DIR="$LICENSE_DIR" clean all
}

prepare_build_tree() {
    log "Preparing shared source links inside $BUILD_SOURCE"

    for name in common io mk storage rpc lua rpcgen; do
        replace_link "$BUILD_SOURCE/cnet/$name" "../share/$name"
    done

    for name in common io mk storage rpc lua rpcgen; do
        replace_link "$BUILD_SOURCE/cskill/$name" "../shareCskill/$name"
    done

    replace_link "$BUILD_SOURCE/cgame/lua" "../share/lua"

    mkdir -p "$BUILD_ROOT/iolib/inc"
    local header
    local headers=(gamed/auctionsyslib.h gamed/sysauctionlib.h gdbclient/db_if.h gamed/factionlib.h gamed/gsp_if.h gamed/mailsyslib.h gamed/privilege.hxx gamed/sellpointlib.h gamed/stocklib.h gamed/webtradesyslib.h gamed/kingelectionsyslib.h gamed/pshopsyslib.h gdbclient/db_os.h)
    for header in "${headers[@]}"; do
        replace_link "$BUILD_ROOT/iolib/inc/$(basename "$header")" "$BUILD_SOURCE/cnet/$header"
    done
    replace_link "$BUILD_ROOT/iolib/inc/glog.h" "$BUILD_SOURCE/share/common/glog.h"
    replace_link "$BUILD_ROOT/iolib/inc/luabase.h" "$BUILD_SOURCE/share/io/luabase.h"
}

prepare() {
    require_command git
    require_command make
    require_command tar
    require_command g++
    prepare_layout
    sync_source
    prepare_license_sdk
    prepare_build_tree
}

build_lua() {
    log "Building Lua libraries"
    make -C "$BUILD_SOURCE/share/lua/src" -j"$JOBS" linux
    make -C "$BUILD_SOURCE/shareCskill/lua/src" -j"$JOBS" linux
}

generate_rpc() {
    log "Generating cnet RPC sources"
    (
        cd "$BUILD_SOURCE/cnet"
        ./rpcgen rpcalls.xml
    )
}

build_network_libraries() {
    log "Building network integration libraries"
    make -C "$BUILD_SOURCE/cnet/logclient" -f Makefile.gs -j"$JOBS" lib
    make -C "$BUILD_SOURCE/cnet/gamed" -j"$JOBS" lib
    make -C "$BUILD_SOURCE/cnet/gdbclient" -j"$JOBS" lib
    make -C "$BUILD_SOURCE/cnet/io" -j"$JOBS" lib
}

prepare_iolib_archives() {
    log "Linking integration archives under $BUILD_ROOT/iolib"
    replace_link "$BUILD_ROOT/iolib/libgsio.a" "$BUILD_SOURCE/cnet/io/libgsio.a"
    replace_link "$BUILD_ROOT/iolib/libdbCli.a" "$BUILD_SOURCE/cnet/gdbclient/libdbCli.a"
    replace_link "$BUILD_ROOT/iolib/libskill.a" "$BUILD_SOURCE/cskill/skill/libskill.a"
    replace_link "$BUILD_ROOT/iolib/libgsPro2.a" "$BUILD_SOURCE/cnet/gamed/libgsPro2.a"
    replace_link "$BUILD_ROOT/iolib/liblogCli.a" "$BUILD_SOURCE/cnet/logclient/liblogCli.a"
}

build_skills() {
    log "Building skill libraries"
    make -C "$BUILD_SOURCE/cskill/skill" -j"$JOBS" all
    make -C "$BUILD_SOURCE/cskill" -j"$JOBS" all
}

build_daemons() {
    local daemon
    log "Building network daemons"
    for daemon in gauthd logservice gacd glinkd gdeliveryd gamedbd uniquenamed gfaction; do
        make -C "$BUILD_SOURCE/cnet/$daemon" -j"$JOBS"
    done
}

build_game() {
    log "Building game server prerequisites"
    ln -sf "$BUILD_SOURCE/share/lua/src/liblua.a" "$BUILD_SOURCE/cgame/liblua.a"
    ln -sf "$LICENSE_DIR/LicenseCli.a" "$BUILD_SOURCE/cgame/LicenseCli.a"
    replace_link "$BUILD_SOURCE/cgame/gs/libskill.so" "$BUILD_SOURCE/cskill/libskill.so"

    make -C "$BUILD_SOURCE/cgame/libcm" -j"$JOBS"
    make -C "$BUILD_SOURCE/cgame/collision" -j"$JOBS"
    mkdir -p "$BUILD_SOURCE/cgame/libgs/io" "$BUILD_SOURCE/cgame/libgs/gs" "$BUILD_SOURCE/cgame/libgs/db" "$BUILD_SOURCE/cgame/libgs/sk" "$BUILD_SOURCE/cgame/libgs/log"
    make -C "$BUILD_SOURCE/cgame" -j"$JOBS" lib
    make -C "$BUILD_SOURCE/cgame/gs" -j"$JOBS" solib
    make -C "$BUILD_SOURCE/cgame/gs" -j"$JOBS" gs
}

build_all() {
    [[ -d "$BUILD_SOURCE" ]] || prepare
    build_lua
    generate_rpc
    build_network_libraries
    build_skills
    prepare_iolib_archives
    build_daemons
    build_game
}

deploy_server() {
    local mapping
    local source_relative
    local runtime_relative
    local source
    local staged
    local destination
    local backup
    local staging_root="$PW_ROOT/run/server-deploy.next"
    local ldd_output
    local -a existing_files=()
    local -a new_files=()

    [[ -d "$BUILD_SOURCE" ]] || die "build source does not exist; run prepare and build first"
    assert_under_pw_root "$SERVER_ROOT"
    assert_under_pw_root "$SERVER_BACKUP_ROOT"
    remove_under_pw_root "$staging_root"
    mkdir -p "$staging_root" "$SERVER_ROOT" "$SERVER_BACKUP_ROOT"

    log "Staging runtime artifacts for $SERVER_ROOT"
    for mapping in "${SERVER_ARTIFACTS[@]}"; do
        IFS='|' read -r source_relative runtime_relative <<<"$mapping"
        source="$BUILD_SOURCE/$source_relative"
        staged="$staging_root/$runtime_relative"
        [[ -s "$source" ]] || die "missing build artifact: $source"
        mkdir -p "$(dirname "$staged")"
        install -m 0755 "$source" "$staged"
    done

    log "Validating staged runtime dependencies"
    for mapping in "${SERVER_ARTIFACTS[@]}"; do
        IFS='|' read -r source_relative runtime_relative <<<"$mapping"
        staged="$staging_root/$runtime_relative"
        ldd_output="$(ldd "$staged" 2>&1 || true)"
        if grep -q 'not found' <<<"$ldd_output"; then
            printf '%s\n' "$ldd_output" >&2
            die "unresolved runtime dependency: $runtime_relative"
        fi
    done

    log "Backing up one runtime generation"
    for mapping in "${SERVER_ARTIFACTS[@]}"; do
        IFS='|' read -r source_relative runtime_relative <<<"$mapping"
        destination="$SERVER_ROOT/$runtime_relative"
        backup="$SERVER_BACKUP_ROOT/$runtime_relative"
        assert_under_pw_root "$destination"
        assert_under_pw_root "$backup"
        mkdir -p "$(dirname "$destination")" "$(dirname "$backup")"
        if [[ -f "$destination" ]]; then
            install -m 0755 "$destination" "$backup.next"
            mv -Tf "$backup.next" "$backup"
            existing_files+=("$runtime_relative")
        else
            new_files+=("$runtime_relative")
        fi
    done

    rollback_server_deploy() {
        local relative
        local restore_source
        local restore_destination
        trap - ERR
        printf '%s\n' 'ERROR: runtime deploy failed; restoring previous binaries' >&2
        for relative in "${existing_files[@]}"; do
            restore_source="$SERVER_BACKUP_ROOT/$relative"
            restore_destination="$SERVER_ROOT/$relative"
            install -m 0755 "$restore_source" "$restore_destination.next" || true
            mv -Tf "$restore_destination.next" "$restore_destination" || true
        done
        for relative in "${new_files[@]}"; do
            rm -f -- "$SERVER_ROOT/$relative"
        done
    }

    trap rollback_server_deploy ERR
    log "Deploying runtime artifacts"
    for mapping in "${SERVER_ARTIFACTS[@]}"; do
        IFS='|' read -r source_relative runtime_relative <<<"$mapping"
        staged="$staging_root/$runtime_relative"
        destination="$SERVER_ROOT/$runtime_relative"
        install -m 0755 "$staged" "$destination.next"
        mv -Tf "$destination.next" "$destination"
    done
    trap - ERR

    remove_under_pw_root "$staging_root"
    log "Runtime deployment complete; previous binaries are under $SERVER_BACKUP_ROOT"
}

build_and_deploy() {
    build_all
    case "$DEPLOY_AFTER_BUILD" in
        1|true|yes) deploy_server ;;
        0|false|no) log "Skipping runtime deployment because PW_DEPLOY_AFTER_BUILD=$DEPLOY_AFTER_BUILD" ;;
        *) die "invalid PW_DEPLOY_AFTER_BUILD value: $DEPLOY_AFTER_BUILD" ;;
    esac
}

copy_artifact() {
    local source="$1"
    local destination="$2"
    [[ -f "$source" ]] || die "missing build artifact: $source"
    install -m 0755 "$source" "$destination"
}

package_release() {
    local revision
    local release_id
    local release_dir

    revision="$(git -C "$SOURCE_ROOT" rev-parse --short HEAD)"
    release_id="${PW_RELEASE_ID:-$revision-$(date -u +%Y%m%d%H%M%S)}"
    release_dir="$RELEASES_ROOT/$release_id"
    assert_under_pw_root "$release_dir"
    [[ ! -e "$release_dir" ]] || die "release already exists: $release_dir"

    log "Packaging release $release_id"
    mkdir -p "$release_dir/bin" "$release_dir/lib"

    copy_artifact "$BUILD_SOURCE/cgame/gs/gs" "$release_dir/bin/gs"
    copy_artifact "$BUILD_SOURCE/cnet/gfaction/gfactiond" "$release_dir/bin/gfactiond"
    copy_artifact "$BUILD_SOURCE/cnet/gauthd/gauthd" "$release_dir/bin/gauthd"
    copy_artifact "$BUILD_SOURCE/cnet/uniquenamed/uniquenamed" "$release_dir/bin/uniquenamed"
    copy_artifact "$BUILD_SOURCE/cnet/gamedbd/gamedbd" "$release_dir/bin/gamedbd"
    copy_artifact "$BUILD_SOURCE/cnet/gdeliveryd/gdeliveryd" "$release_dir/bin/gdeliveryd"
    copy_artifact "$BUILD_SOURCE/cnet/glinkd/glinkd" "$release_dir/bin/glinkd"
    copy_artifact "$BUILD_SOURCE/cnet/gacd/gacd" "$release_dir/bin/gacd"
    copy_artifact "$BUILD_SOURCE/cnet/logservice/logservice" "$release_dir/bin/logservice"
    copy_artifact "$BUILD_SOURCE/cgame/gs/libtask.so" "$release_dir/lib/libtask.so"
    copy_artifact "$BUILD_SOURCE/cskill/libskill.so" "$release_dir/lib/libskill.so"

    (
        cd "$release_dir"
        find bin lib -type f -print0 | sort -z | xargs -0 sha256sum > manifest.sha256
    )

    ln -sfn "$release_dir" "$CURRENT_LINK.next"
    mv -Tf "$CURRENT_LINK.next" "$CURRENT_LINK"
    printf '%s\n' "$release_id" > "$PW_ROOT/RELEASE"
    log "Activated $CURRENT_LINK -> $release_dir"
}

clean_build() {
    log "Removing disposable build tree"
    remove_under_pw_root "$BUILD_ROOT"
}

status() {
    printf 'SOURCE_ROOT=%s\n' "$SOURCE_ROOT"
    printf 'PW_ROOT=%s\n' "$PW_ROOT"
    printf 'BUILD_SOURCE=%s\n' "$BUILD_SOURCE"
    printf 'LICENSE_DIR=%s\n' "$LICENSE_DIR"
    printf 'SERVER_ROOT=%s\n' "$SERVER_ROOT"
    printf 'SERVER_BACKUP_ROOT=%s\n' "$SERVER_BACKUP_ROOT"
    printf 'DEPLOY_AFTER_BUILD=%s\n' "$DEPLOY_AFTER_BUILD"
    printf 'CURRENT=%s\n' "$(readlink "$CURRENT_LINK" 2>/dev/null || true)"
}

usage() {
    cat <<'EOF'
Usage: ./build.sh <command>

Commands:
  prepare   Create /opt layout and isolated build source
  build     Build and deploy runtime binaries with one backup generation
  deploy    Deploy existing build outputs to /opt/perfectworld/server
  package   Create and activate an immutable release
  all       Prepare, build, deploy, and package
  clean     Remove only /opt/perfectworld/build
  status    Print resolved paths

Set PW_DEPLOY_AFTER_BUILD=0 for a compile-only build.
EOF
}

command="${1:-all}"
case "$command" in
    prepare) prepare ;;
    build) build_and_deploy ;;
    deploy|install) deploy_server ;;
    package) package_release ;;
    all) prepare; build_and_deploy; package_release ;;
    clean) clean_build ;;
    status) status ;;
    -h|--help|help) usage ;;
    *) usage >&2; die "unknown command: $command" ;;
esac
