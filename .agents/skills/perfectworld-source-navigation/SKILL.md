---
name: perfectworld-source-navigation
description: Navigate the Perfect World server source, identify ownership across cgame, cnet, cskill, share, and shareCskill, and trace entry points, configuration, generated code, and link dependencies. Use for feature discovery, impact analysis, or locating the correct module before editing this repository.
---

# Perfect World Source Navigation

Read `docs/engineering/codebase-knowledge.md` before traversal. Use `$perfectworld-shared-knowledge` to consolidate every verified, durable architecture, style, pattern, invariant, dependency, or hazard discovered during navigation.

1. Start from the process named by the request: `gs` is under `cgame/gs`; backend daemons are under `cnet/<daemon>`; skill runtime is under `cskill`.
2. Read the nearest `Makefile`, process entry point, and referenced configuration section before following symbols.
3. Search both declarations and callers with `git grep`; check mirrored code under `share` and `shareCskill` before changing common infrastructure.
4. Treat RPC/stub files as generated until their XML or generator input is identified. Change the source definition and regenerate related outputs together.
5. Trace protocol and persistent-data changes through sender, receiver, marshal order, storage schema, and rollback compatibility.
6. Report the owning executable, affected libraries, configuration keys, generated files, and narrow validation target.

Preserve legacy encodings, packet layout, packing, integer widths, and existing coding style.
