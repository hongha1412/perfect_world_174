---
name: perfectworld-protocol-services
description: Modify Perfect World network protocols and backend services safely. Use for cnet RPC or packet changes, daemon interactions, service configuration, authentication, delivery, faction, database, unique-name, anti-cheat, logging, and persistent-storage behavior.
---

# Perfect World Protocol Services

Read `docs/engineering/codebase-knowledge.md` before tracing or changing services. Use `$perfectworld-shared-knowledge` to preserve newly verified protocol, configuration, persistence, compatibility, and service-interaction patterns.

1. Identify every producer and consumer of the protocol or structure with `git grep`.
2. Locate the generator source, commonly RPC XML, before editing generated stubs, states, or protocol classes.
3. Preserve protocol IDs, field order, signedness, widths, marshal order, structure packing, and backward compatibility.
4. For configuration changes, trace the section/key lookup and startup default for every affected daemon.
5. For storage changes, document existing-record behavior, upgrade requirements, rollback limits, and interactions with `gamedbd` or `uniquenamed`.
6. Build the narrow daemon or library first, then run the full isolated build through `./build.sh`.
7. Do not start, stop, signal, or attach to live services without explicit approval and a reviewed non-production configuration.

Report affected processes, wire/storage compatibility, generated outputs, configuration impact, and validation performed.
