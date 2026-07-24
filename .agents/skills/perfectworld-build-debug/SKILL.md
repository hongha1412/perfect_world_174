---
name: perfectworld-build-debug
description: Build and diagnose this legacy Perfect World C++ server safely with the isolated /opt/perfectworld pipeline. Use for dependency audits, compiler or linker failures, reproducible builds, artifact verification, packaging, deployment-path review, and release activation.
---

# Perfect World Build Debug

## Safe Pipeline

1. Run `./build.sh status` to inspect resolved paths.
2. Run `PW_JOBS=4 ./build.sh prepare` to copy only Git-indexed source into `/opt/perfectworld/build/source` and prepare dependencies.
3. Run `PW_JOBS=4 ./build.sh build`; diagnose failures inside the isolated build copy, then make source fixes in the Git worktree.
4. Repeat `prepare` before the final reproducibility build so no stale generated files or objects are reused.
5. Run `./build.sh package` only after a successful build and final source commit; it creates an immutable release and atomically updates `/opt/perfectworld/current`.

## Guardrails

- Never build or clean directly in `/home/workspace`.
- Never recreate historical `/root/*` compatibility links or `/home/<daemon>` deploy directories.
- Treat `/opt/perfectworld/build` as disposable; do not place configuration or persistent data there.
- Preserve `/opt/perfectworld/etc`, `data`, `log`, `run`, `backup`, and existing releases.
- Keep `/home/license.conf` unchanged. Require the legitimate SDK in `/opt/perfectworld/vendor/licenseclient/vm` for runnable protected services; the fallback is fail-closed.

## Verification

- Verify expected executables and shared libraries with `stat` and `file`.
- Run `ldd` on every ELF artifact and reject any `not found` dependency.
- Validate `manifest.sha256` from the release directory and inspect the `current` symlink.
- Run `git diff --check` and require a clean worktree before declaring the source reproducible.
