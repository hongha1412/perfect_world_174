---
name: perfectworld-build-debug
description: Build and diagnose this legacy Perfect World C++ server safely with the isolated /opt/perfectworld pipeline. Use for dependency audits, compiler or linker failures, reproducible builds, artifact verification, packaging, deployment-path review, and release activation.
---

# Perfect World Build Debug

Read `docs/engineering/codebase-knowledge.md` before diagnosis. Use `$perfectworld-shared-knowledge` to record verified build ordering, object provenance, ABI, deployment, or runtime hazards that future work must reuse.

## Safe Pipeline

1. Run `./build.sh status` to inspect resolved paths.
2. Run `PW_JOBS=4 ./build.sh prepare` to copy only Git-indexed source into `/opt/perfectworld/build/source` and prepare dependencies.
3. Run `PW_JOBS=4 PW_DEPLOY_AFTER_BUILD=0 ./build.sh build` for compile-only diagnosis, or omit `PW_DEPLOY_AFTER_BUILD=0` to deploy successful outputs into `/opt/perfectworld/server`.
4. Repeat `prepare` before the final reproducibility build so no stale generated files or objects are reused.
5. Run `./build.sh package` only after a successful build and final source commit; it creates an immutable release and atomically updates `/opt/perfectworld/current`.

## Guardrails

- Never build or clean directly in `/home/workspace`.
- Never recreate historical `/root/*` compatibility links or `/home/<daemon>` deploy directories.
- Runtime deploys mirror the existing service directories under `/opt/perfectworld/server` and keep exactly one prior binary generation under `/opt/perfectworld/backup/server`.
- Treat `/opt/perfectworld/build` as disposable; do not place configuration or persistent data there.
- Preserve `/opt/perfectworld/etc`, `data`, `log`, `run`, `backup`, and existing releases.
- Keep `/home/license.conf` unchanged. Require the legitimate SDK in `/opt/perfectworld/vendor/licenseclient/vm` for runnable protected services; the fallback is fail-closed.

## Verification

- Verify expected executables and shared libraries with `stat` and `file`.
- Run `ldd` on every ELF artifact and reject any `not found` dependency.
- Validate `manifest.sha256` from the release directory and inspect the `current` symlink.
- Run `git diff --check` and require a clean worktree before declaring the source reproducible.
