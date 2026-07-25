---
name: perfectworld-shared-knowledge
description: Maintain and consume the canonical Perfect World engineering knowledge shared by developers, AI agents, and IDE assistants. Use before any codebase investigation, traversal, architecture analysis, debugging, planning, implementation, review, refactor, or build-system change, and whenever work discovers a durable architecture fact, code style, pattern, invariant, dependency, or hazard that other contributors should reuse.
---

# Perfect World Shared Knowledge

1. Read `AGENTS.md` and `docs/engineering/codebase-knowledge.md` before traversing source or proposing a code change.
2. Identify the relevant architecture, style, pattern, invariant, and validation entries before choosing an implementation.
3. Treat source, build files, runtime configuration lookup code, and reproducible command output as evidence. Do not record guesses as facts.
4. Add newly verified, durable knowledge to `docs/engineering/codebase-knowledge.md` in the same change that benefits from it.
5. Consolidate findings into the existing section instead of appending duplicate notes or a chronological investigation log.
6. If source contradicts the knowledge file, verify the current behavior, update the knowledge file, and follow the source-compatible pattern.
7. Exclude secrets, credentials, host-specific values, transient process state, temporary paths, raw stack traces, and unconfirmed hypotheses.
8. Before finishing any coding action, state which knowledge sections governed the change and whether the canonical knowledge required an update.

A task is incomplete when it introduces or relies on a reusable architecture, style, pattern, invariant, dependency, or hazard without reflecting that information in the canonical knowledge.