# Build and Deploy Audit

Audited on 2026-07-24 for the source tree at `/home/workspace`.

## Current Deploy Destinations

`build.sh` copies build artifacts directly to:

- `/home/gamed/gs`
- `/home/gamed/libtask.so`
- `/home/gamed/libskill.so`
- `/home/gfactiond/gfactiond`
- `/home/gauthd/gauthd`
- `/home/uniquenamed/uniquenamed`
- `/home/gamedbd/gamedbd`
- `/home/gdeliveryd/gdeliveryd`
- `/home/glinkd/glinkd`
- `/home/gacd/gacd`
- `/home/logservice/logservice`

The protection-copy function also writes selected binaries to `/root/get_protects/`.

The `cgame/gs/Makefile` deploys `gs` and `libtask.so` to `/home/gamed/` as part of its normal `gs` build target and then runs `chmod -R 0755 /home`.

None of these deployment directories existed during the audit.

## Hard-Coded Paths

Build-time paths:

- `cgame/Rules.make`: `/root/iolib`, `/root/cgame`, and `/usr/local/ssl/lib`.
- `cgame/gs/Makefile`: `/root/cnet/licenseclient/vm`.
- `build.sh`: `~/share`, `/root/share`, `/root/cskill`, `/home/<daemon>`, and `/root/get_protects`.
- `build.sh` uses `~/cgame` and `~/`; under the root account these resolve to `/root`, not `/home/workspace`.

Runtime paths:

- Multiple daemons load the license configuration from `/home/license.conf`.
- `logservice` defaults to files under `/var/log`, including `world2.log`, `world2.err`, chat/cash/trace logs, and statistics logs.

## Effects of Running the Current Script

The setup section runs before argument handling. Running `./build.sh` with any argument, or with no argument, can immediately:

1. Remove and recreate `cnet/common`, `cnet/io`, `cnet/mk`, `cnet/storage`, `cnet/rpc`, `cnet/lua`, and `cnet/rpcgen` as symlinks.
2. Delete every current file in `iolib/inc`. The directory currently contains 13 regular header files.
3. Delete every `iolib/lib*` file. The current directory contains large static libraries.
4. Rewrite `cgame/Rules.make` in place with `sed -i`.
5. Delete the current 166 MB `cgame/gs/libskill.so` and replace it with a symlink.

The proposed symlinks are currently unsafe because they resolve through `/root/share` and `/root/cskill`, which do not exist. This produces missing or dangling build inputs.

Build targets also run widespread `make clean` operations. The source tree currently contains 786 `*.o`, `*.a`, and `*.so` artifacts totaling about 2.59 GiB; many can be deleted or replaced.

RPC generation and skill generation can rewrite generated source files. The build uses `-j32` on a host with approximately 9.2 GiB RAM, which can cause memory pressure.

The script does not use `set -e`. A failed `cd`, compile, or link does not reliably stop later steps. In the `all` flow, deployment functions run after build functions, so stale pre-existing binaries may be copied even when a preceding build failed.

## Recommended Unified Layout

Use `/opt/perfectworld` as the only product root:

```
/opt/perfectworld/
  src/                 Git working tree
  build/               Disposable compiler output
  releases/<id>/
    bin/               Daemon executables
    lib/               libskill.so and libtask.so
    manifest.sha256    Release checksums
  current -> releases/<id>
  etc/                 Configuration and license files
  data/                Persistent databases and mutable game data
  log/                 Runtime logs
  run/                 PID files and sockets
  backup/              Pre-deploy binary/config backups
```

## Required Refactor

1. Introduce one root variable, for example `PW_ROOT=/opt/perfectworld`.
2. Derive `SRC_ROOT`, `BUILD_ROOT`, `RELEASE_ROOT`, `CONFIG_ROOT`, `DATA_ROOT`, and `LOG_ROOT` from it.
3. Replace `echo *game`, `echo *net`, `~`, and absolute `/root`/`/home` build paths with paths derived from the script directory.
4. Split the workflow into explicit commands: `prepare`, `generate`, `build`, `package`, `deploy`, and `activate`.
5. Make `build` write only under `build/`; remove all deployment copies and permission changes from Makefiles.
6. Make `deploy` create a new immutable release directory, verify checksums, and never overwrite `etc/` or `data/`.
7. Activate releases atomically by switching the `current` symlink. Roll back by switching it to the previous release.
8. Configure systemd units to execute `/opt/perfectworld/current/bin/<daemon>` and read configuration from `/opt/perfectworld/etc`.
9. Replace hard-coded `/home/license.conf` and log locations with configuration values or build-time defaults under `PW_ROOT`.
10. Retain temporary compatibility symlinks only during migration, then remove them after all services use the unified layout.

Do not migrate persistent data and binaries in one untested step. First refactor and validate the build in isolation, then package a release, then migrate one non-production service before changing the full topology.
