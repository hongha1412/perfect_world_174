# Build and Release Pipeline

Implemented on 2026-07-24 for the Git worktree at `/home/workspace`.

## Unified Layout

All generated, packaged, and runtime product paths are rooted at `/opt/perfectworld`:

```text
/opt/perfectworld/
  build/source/          disposable isolated source and compiler output
  releases/<id>/bin/     immutable daemon executables
  releases/<id>/lib/     immutable shared libraries
  current -> releases/<id>
  etc/                   runtime configuration
  data/                  mutable game and persistent data
  log/                    runtime and build logs
  run/                    PID files and sockets
  backup/                 operator-managed backups
  vendor/licenseclient/vm proprietary license SDK or fail-closed build shim
```

`/home/license.conf` remains the single accepted external operational path for compatibility with the existing binaries. It is not modified by the build.

## Commands

```bash
cd /home/workspace
./build.sh status
PW_JOBS=4 ./build.sh prepare
PW_JOBS=4 ./build.sh build
./build.sh package
```

- `prepare` creates the product layout and replaces only `/opt/perfectworld/build/source` with a copy of Git-indexed files.
- `build` compiles in the isolated copy and writes no build products into `/home/workspace`.
- `package` creates `/opt/perfectworld/releases/<git>-<utc-timestamp>`, writes `manifest.sha256`, and atomically switches `/opt/perfectworld/current`.
- `clean` removes only `/opt/perfectworld/build` after verifying that the target is under the configured product root.
- `all` performs prepare, build, and package in order.

## Data Safety

Running `prepare` or `build` does not overwrite existing runtime configuration, game data, logs, backups, or releases. The destructive operations are guarded and limited to the disposable build tree under `/opt/perfectworld/build`.

Running `package` adds a new immutable release and changes only the `current` symlink plus `/opt/perfectworld/RELEASE`. It does not start, stop, or restart any daemon and does not write to historical `/home/<daemon>` or `/root` deployment paths.

The source worktree is copied with `git ls-files`; therefore untracked files are intentionally excluded. Stage intended new source files before `prepare`.

## License SDK

The original proprietary `LicenseCli.a` and `liblicense.h` were not present on the server. The pipeline builds `tools/license-fallback` when they are missing so compile and link validation can complete. This fallback is deliberately fail-closed: protected services cannot initialize successfully with it.

Install the legitimate SDK as:

```text
/opt/perfectworld/vendor/licenseclient/vm/LicenseCli.a
/opt/perfectworld/vendor/licenseclient/vm/liblicense.h
```

## Artifacts

Each release contains:

- `bin/gs`, `gfactiond`, `gauthd`, `uniquenamed`, `gamedbd`, `gdeliveryd`, `glinkd`, `gacd`, and `logservice`
- `lib/libtask.so` and `lib/libskill.so`
- `manifest.sha256` covering all packaged files

Validate a release from its directory with `sha256sum -c manifest.sha256`, and verify dynamic dependencies with `ldd` before any runtime rollout.

## Rollback

Activation is only a symlink switch. Roll back by atomically pointing `/opt/perfectworld/current` to a previously verified directory under `/opt/perfectworld/releases`. Runtime service changes and data migrations remain separate operator-controlled steps.
