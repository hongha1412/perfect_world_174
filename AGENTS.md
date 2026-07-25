# Perfect World Server Source Instructions

## Scope

These instructions apply to the entire `/home/workspace` tree.

## Repository Layout

- `cgame/`: game simulation and the `gs` process. Core gameplay lives in `cgame/gs/`; collision, task, item, AI, instance, pathfinding, and template code live in its subdirectories.
- `cnet/`: network and backend daemons, including `glinkd`, `gdeliveryd`, `gauthd`, `gamedbd`, `gfactiond`, `uniquenamed`, `logservice`, and `gacd`.
- `cskill/`: skill runtime, generated skill stubs, expressions, and `libskill.so`.
- `share/` and `shareCskill/`: shared networking, RPC, storage, Lua, and Makefile infrastructure.
- `header/` and `iolib/`: exported compatibility headers and link-time integration points.
- `build.sh`: isolated build and release pipeline rooted at `/opt/perfectworld`.

## Shared Knowledge Contract

- `docs/engineering/codebase-knowledge.md` is the canonical engineering knowledge shared by developers, AI agents, code-review tools, and IDE assistants.
- Use `$perfectworld-shared-knowledge` before any investigation, traversal, debugging, planning, implementation, review, refactor, or build-system change.
- Read the relevant knowledge sections before choosing an implementation or editing code.
- Add every newly verified, durable architecture fact, code style, pattern, invariant, dependency, or hazard to the canonical knowledge in the same change.
- Consolidate findings into existing sections. Do not create competing knowledge documents or leave reusable knowledge only in chat, tickets, IDE history, or personal notes.
- Source and reproducible behavior override stale documentation; update the knowledge file when a conflict is verified.
- Never record secrets, credentials, host-specific values, transient process state, raw debugging logs, or unconfirmed hypotheses.

## Required Workflow

1. Read `docs/engineering/codebase-knowledge.md` and identify the governing patterns and invariants.
2. Identify the owning process and module before editing.
3. Read the nearest `Makefile`, relevant entry point, configuration section names, and protocol definitions.
4. Trace callers and consumers across `cgame`, `cnet`, and `cskill`; protocol and persistent-data changes are rarely local.
5. Make the smallest ABI-compatible change and preserve the local legacy style.
6. Update canonical knowledge when discovery yields reusable information.
7. Validate the narrowest affected target first. Broaden validation only after the focused target succeeds.
8. Report knowledge consulted or updated, commands run, binaries affected, configuration impact, migration needs, and validation gaps.

## Safety Rules

- Use `./build.sh prepare` before `./build.sh build`; compilation occurs in `/opt/perfectworld/build/source`, never in the Git worktree.
- `./build.sh build` deploys successful outputs to `/opt/perfectworld/server` by default and keeps one previous binary generation under `/opt/perfectworld/backup/server`. Use `PW_DEPLOY_AFTER_BUILD=0` for compile-only validation.
- Treat `./build.sh package` as a release activation operation because it updates `/opt/perfectworld/current`; `install` and `deploy` update the runtime server tree only.
- Do not bypass `build.sh` with old compatibility links under `/root` or deploy copies under `/home/<daemon>`.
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

- Start with read-only inspection, dependency checks, and `$perfectworld-build-debug`.
- Prefer targeted commands such as `make -C cnet/glinkd <target>` or `make -C cgame/gs/<submodule> <target>` after path prerequisites are prepared.
- Keep `DEBUG_VERSION=true` and other behavior-changing variables explicit.
- No automated test suite was discovered. Use compile/link checks plus focused static tracing; runtime smoke tests require approval and a non-production configuration.
- The proprietary license SDK belongs at `/opt/perfectworld/vendor/licenseclient/vm`; the bundled fallback is compile-only and deliberately prevents protected services from starting.
- `/home/license.conf` is the only accepted operational path outside `/opt/perfectworld`.

## Project Skills

- Use `$perfectworld-shared-knowledge` from `.agents/skills/perfectworld-shared-knowledge/SKILL.md` before all source discovery and coding work, and to maintain `docs/engineering/codebase-knowledge.md`.
- Use `$perfectworld-source-navigation` from `.agents/skills/perfectworld-source-navigation/SKILL.md` to locate owners, entry points, dependencies, and configuration surfaces.
- Use `$perfectworld-build-debug` from `.agents/skills/perfectworld-build-debug/SKILL.md` to prepare isolated builds and diagnose compiler/linker/runtime failures.
- Use `$perfectworld-protocol-services` from `.agents/skills/perfectworld-protocol-services/SKILL.md` for RPC, packet, daemon-to-daemon, configuration, and persistence changes.
