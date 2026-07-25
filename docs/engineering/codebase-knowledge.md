# Perfect World Codebase Knowledge

This is the canonical engineering knowledge for `/home/workspace`. Developers, AI agents, code-review tools, and IDE assistants must read the relevant sections before changing code and update this file when investigation reveals durable information that future work should reuse.

## Knowledge Contract

- Keep one shared source of truth here; do not create competing architecture or style notes.
- Record verified, durable facts with evidence paths. Source and reproducible build behavior take precedence over this document.
- Update or consolidate existing entries instead of adding duplicate or chronological notes.
- Keep transient debugging output, machine state, credentials, configuration secrets, and hypotheses out of this file.
- Include knowledge updates in the same review or commit as the code that discovered or depends on them.

## Repository Architecture

- `cgame/gs/` owns the main game simulation process and gameplay systems such as items, tasks, AI, instances, templates, and pathfinding (`cgame/gs/Makefile`).
- `cnet/<daemon>/` owns backend and network processes including authentication, delivery, faction, database, link, unique-name, anti-cheat, and logging services (`cnet/*/Makefile`).
- `cskill/` owns the skill runtime and generated skill implementation; `shareCskill/` mirrors shared infrastructure used by that runtime.
- `share/` contains common networking, protocol, RPC, storage, Lua, threading, configuration, and build infrastructure used across multiple processes.
- `header/` and `iolib/` provide exported compatibility headers and link-time integration artifacts.
- Process ownership must be identified before editing. Cross-process protocol and persistent-data changes require tracing every producer, consumer, and storage boundary.

## Build And Deployment

- `/home/workspace` is the Git worktree; do not compile or clean generated objects in it.
- `./build.sh prepare` creates the isolated source tree at `/opt/perfectworld/build/source` from Git-indexed worktree files and prepares dependencies (`build.sh`).
- `./build.sh build` builds all runtime artifacts and deploys by default. Set `PW_DEPLOY_AFTER_BUILD=0` for compile-only validation (`build.sh`).
- Runtime artifacts live under `/opt/perfectworld/server`; deployment keeps one previous binary generation under `/opt/perfectworld/backup/server` (`build.sh`).
- `/opt/perfectworld/build` is disposable. Runtime configuration, data, logs, and persistent state must not be placed there.
- Run a fresh `prepare` before the final reproducibility build because the legacy Makefiles do not track compiler-flag changes as dependencies.

## C++ And Local Style

- Shared rules compile legacy GNU C++20 with `-fpermissive`, `PRAGMA_PACK=4`, epoll, pthread variants, and legacy warning suppression (`share/mk/gcc.defs.mk`).
- Preserve the style of the nearest file: indentation, naming, brace placement, macro usage, error handling, and include order. Do not mass-format or modernize unrelated code.
- Make the smallest ABI-compatible change. Preserve packet sizes, field order, enum values, signedness, integer widths, serialization order, and structure packing.
- Preserve existing file encoding and line endings. Some legacy comments and runtime data are not UTF-8.
- Generated RPC, state, stub, and skill files must be traced to their generator input before editing; regenerate related outputs together.

## Shared-Code And ABI Patterns

- `gnet_map` changes between `std::map` and `__gnu_cxx::hash_map` when `USE_HASH_MAP` changes (`share/common/map.h`). Do not expose a macro-dependent container type across translation units that may be compiled with different flags. Use an explicit stable type for shared ABI surfaces.
- Single-thread shared objects use `.o`; multi-thread shared objects conventionally use `_m.o` (`share/mk/gcc.defs.mk`, `share/mk/gcc.rules.mk`). Never reuse the same object path for sources compiled with different thread or feature flags.
- Target-specific sources that are compiled under incompatible flags need target-specific object names or explicit rules. `cnet/gamed/Makefile` uses a dedicated `matcher_m.o` so its multi-thread build cannot contaminate the single-thread `cnet/common/matcher.o` consumed by `gdeliveryd` and `gfactiond`.
- Function-local registries and other shared singleton state must use a representation that is identical in every translation unit. `Security::Map` is explicitly `std::map` for this reason (`share/io/security.h`).
- Link success alone does not prove ABI compatibility. When shared headers depend on macros, inspect compile flags, object provenance, symbols, and runtime initialization behavior.

## Daemon And Configuration Patterns

- Daemon entry points normally validate a configuration path, initialize logging, configure `Protocol::Server` or `Protocol::Client` managers, and then enter the thread/poll loop (`cnet/*/*.cpp`).
- Configuration is commonly loaded through `Conf::GetInstance()` and looked up by manager identification plus section/key names. Trace defaults and every consuming daemon before changing a key.
- Relative runtime assets such as Lua scripts, filters, and data tables are resolved from the daemon working directory. Smoke tests must run from the corresponding runtime directory.
- Operational license client configuration is read from `/home/license.conf`; do not duplicate credentials or operational values in source or documentation.

## Protocol And Persistence Rules

- Identify generated protocol definitions and preserve protocol IDs, marshal order, field layout, and backward compatibility.
- Trace protocol changes through sender, receiver, state tables, generated stubs, configuration, and error handling.
- Persistent-data changes require documented behavior for existing records, migration requirements, rollback limits, and effects on `gamedbd` or `uniquenamed`.

## Validation Pattern

- Start with the narrowest affected target after `./build.sh prepare`.
- Reproduce the actual build order when investigating stale or incompatible shared objects; an isolated target build can hide cross-target contamination.
- Finish with a fresh full compile-only build, then deploy through `build.sh` only when runtime replacement is requested and safe.
- Validate ELF outputs with `file` and `ldd`; reject any `not found` dependency.
- Runtime smoke tests require explicit approval, the correct working directory, bounded execution, process cleanup, and checks for crash traces.
- Run `git diff --check` and report affected binaries, configuration impact, compatibility impact, validation performed, and remaining gaps.

## Maintaining This Knowledge

When discovery produces reusable information:

1. Verify it against source, build files, or reproducible behavior.
2. Place it in the existing relevant section.
3. State the invariant or preferred pattern, not the history of one debugging session.
4. Include concrete evidence paths without copying secrets or large code excerpts.
5. Update affected skills or `AGENTS.md` only when the workflow contract itself changes.