# Perfect World Server Source Instructions

## Scope

These instructions apply to the entire `/home/workspace` tree.

## Repository Layout

- `cgame/`: game simulation and the `gs` process. Core gameplay lives in `cgame/gs/`; collision, task, item, AI, instance, pathfinding, and template code live in its subdirectories.
- `cnet/`: network and backend daemons, including `glinkd`, `gdeliveryd`, `gauthd`, `gamedbd`, `gfactiond`, `uniquenamed`, `logservice`, and `gacd`.
- `cskill/`: skill runtime, generated skill stubs, expressions, and `libskill.so`.
- `share/` and `shareCskill/`: shared networking, RPC, storage, Lua, and Makefile infrastructure.
- `header/` and `iolib/`: exported compatibility headers and link-time integration points.
- `build.sh`: legacy orchestration with destructive symlink setup, hard-coded paths, clean builds, deployment copies, and optional protection copies.

## Required Workflow

1. Identify the owning process and module before editing.
2. Read the nearest `Makefile`, relevant entry point, configuration section names, and protocol definitions.
3. Trace callers and consumers across `cgame`, `cnet`, and `cskill`; protocol and persistent-data changes are rarely local.
4. Make the smallest ABI-compatible change and preserve the local legacy style.
5. Validate the narrowest affected target first. Broaden validation only after the focused target succeeds.
6. Report commands run, binaries affected, configuration impact, migration needs, and validation gaps.

## Safety Rules

- Do not run `/home/workspace/build.sh`, `make all`, `make clean`, or install/deploy targets without explicit user approval.
- Do not run `make` in `cgame/gs` without reviewing its recipe: the `gs` target copies binaries into `/home/gamed` and changes permissions under `/home`.
- Do not create `/root/cgame`, `/root/cnet`, `/root/share`, or similar compatibility links unless explicitly requested. The source is under `/home/workspace`, while several Makefiles still reference `/root`.
- Do not overwrite existing executables, `.so`, `.a`, `.o`, database files, or runtime configuration during discovery.
- Do not start, stop, restart, signal, or attach a debugger to a daemon without explicit approval.
- Treat `*.conf`, `*.ini`, `*.cfg`, database files, license files, keys, passwords, and connection strings as secrets. Inspect only required keys and never print secret values.
- Back up generated or deployed artifacts before replacement and keep build output separate from production paths whenever possible.

## Compatibility Constraints

- Shared rules use GNU C++20 with `-fpermissive`, `PRAGMA_PACK=4`, pthreads, epoll, and legacy warning suppression.
- Preserve packet sizes, field order, integer widths, enum values, serialization order, and structure packing.
- Avoid broad modernization, mass formatting, namespace changes, or warning cleanup in feature patches.
- Preserve existing file encoding and line endings. Some legacy comments are not UTF-8.
- Do not edit generated RPC/stub output until the source XML and generation path are identified. Regenerate related outputs together.
- Persistent-data changes require an explicit compatibility and rollback plan for `gamedbd`/`uniquenamed` storage.

## Build Guidance

- Start with read-only inspection: `make -n`, dependency checks, and the `$perfectworld-build-debug` audit script.
- Prefer targeted commands such as `make -C cnet/glinkd <target>` or `make -C cgame/gs/<submodule> <target>` after path prerequisites are prepared.
- Keep `DEBUG_VERSION=true` and other behavior-changing variables explicit.
- No automated test suite was discovered. Use compile/link checks plus focused static tracing; runtime smoke tests require approval and a non-production configuration.

## Project Skills

- Use `$perfectworld-source-navigation` to locate owners, entry points, dependencies, and configuration surfaces.
- Use `$perfectworld-build-debug` to audit prerequisites, prepare a safe build, and diagnose compiler/linker/runtime failures.
- Use `$perfectworld-protocol-services` for RPC, packet, daemon-to-daemon, configuration, and persistence changes.
