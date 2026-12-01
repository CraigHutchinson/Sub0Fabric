# Working in Sub0Fabric

Instructions for agents and people continuing this project. Start with [docs/RESUME.md](docs/RESUME.md) (where it stands), then
[docs/DESIGN.md](docs/DESIGN.md) (the decisions, the shape and the byte formats), [docs/CONTRACTS.md](docs/CONTRACTS.md) (what is shared, and who owns what)
and [docs/BACKLOG.md](docs/BACKLOG.md) (what is next).

style-profile: sub0
overlay: none

## What this is

Sub0Fabric is the family's **append-only, per-writer, crash-safe record log** with a **streaming merging reader**: the one mechanism that Sub0Squad's
job journal (`journal-1`), Sub0Canvas's event log and (later) other domain logs share. It is a C++23 library, namespace `sub0fabric`, in two layers
(`pure`, `io`). It depends on Sub0Platform (the operating-system layer below it: files, locks) and simdjson (JSON), and on **no other Sub0 library**: Squad and
Canvas depend on Fabric, never the reverse. Its design decisions are its own ([docs/DESIGN.md](docs/DESIGN.md), "Decisions").

| read | for |
|---|---|
| [docs/CONTRACTS.md](docs/CONTRACTS.md) | the contracts other repositories build to, who owns what, and each module's responsibility |
| [docs/DESIGN.md](docs/DESIGN.md) | the decisions, layers, record shapes, segment and frame byte formats, ordering, cursors, the store, the budgets and how each is measured |
| [docs/RESUME.md](docs/RESUME.md) | what is built, the last results, what waits on the owner |
| [docs/BACKLOG.md](docs/BACKLOG.md) | what is next (W3 protocol and projection, W4 transports, the Sub0Log adapter, sidecar indexes) |
| [README.md](README.md) | using the library |

## Layout

* `include/sub0fabric/pure/*.hpp`, `src/pure/*.cpp`: the **pure** layer (`sub0fabric::pure`): record, codecs, order and merge, cursor, segment byte
  format, both cursors. No I/O, no clock, no threads, no environment. simdjson stays private to the sources.
* `include/sub0fabric/testing/*.hpp`: the log contract as code, for any backend in any repository (pure only). `conformance/`: the shared vectors.
* `include/sub0fabric/io/*.hpp`, `src/io/*.cpp`: the **io** layer (`sub0fabric::io`): the directory store (writer, reader, merging reader, the
  journal-1 facade) over Sub0Platform. May include pure; pure never includes io (`cmake/CheckLayers.cmake`, test `layering`).
* `tests/`: one executable per area; the list, with area and tier, is `cmake/Tests.cmake`. `tests/fixtures/`: data by kind, with origin in
  `tests/fixtures/README.md`. The test helper is Sub0Platform's `sub0platform/testing/check.hpp`.
* `bench/`: the section 5 budgets as `Sub0Fabric_Bench` (sub0perf, [Sub0Perf docs/PERF_LOOP.md](https://github.com/CraigHutchinson/Sub0Perf)); `perf/metrics.json`
  the deterministic metrics (judged in every tier); `perf/baselines/<host>.json` recorded timings of one machine.
* `cmake/`: dependencies (CPM), layers, test tiers, structure checks.

## Build and test

```bash
cmake --preset default -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++   # CPM_SOURCE_CACHE: the global cache, below
cmake --build --preset default
ctest --preset quick      # what the pre-push gate and CI smoke run (the deterministic benchmark metrics included)
ctest --preset full       # everything but timing
ctest --preset timing     # the local timing run (mains power, quiet machine); never in CI
```

On Windows the toolchain is MinGW-w64 UCRT (WinLibs GCC) with Ninja. Dependencies come through CPM into one global cache outside every repository
(`CPM_SOURCE_CACHE=%USERPROFILE%\.cache\cpm`; never a cache under `build/`), and on the owner's machine the `CPM_<Name>_SOURCE` user-level variables
point at local checkouts (`CPM_Sub0Perf_SOURCE`, and `CPM_Sub0Platform_SOURCE` where set). Activate the pre-push gate once per clone:
`git config core.hooksPath .githooks`, and prove it with `python ../CraigHutchinson.github/tools/ci/hook_check.py --repo .`.

## Code style

* C++23, `-Wall -Wextra -Werror`. camelCase for functions and variables, PascalCase for types, `kName` for constants, `member_` for private data;
  `#pragma once`; `.hpp`/`.cpp`; Doxygen `///` on every public declaration, saying what it is for and its contract, not restating the name.
* `[[nodiscard]]` on functions whose result matters; `std::expected<T, std::string>` for fallible operations; no exceptions across the public API.
* Line length about 160; comments explain why, and cite the review decision (D1-D11) or the DESIGN section a rule comes from.
* The pure layer is deterministic: the same bytes in, the same bytes out, on every machine.

## The contracts are binding

* A change to a clause of [CONTRACTS.md](docs/CONTRACTS.md) or to a vector in `conformance/` is a design change: say which in the commit, and update the
  table of implementations (section 8).
* A new backend runs `checkLogContract` and declares its crash atomicity and durability (L11, L12) before anything uses it.
* A module keeps the one responsibility its row in CONTRACTS.md section 1 gives it. A new module gets a row there, and a layer rule if it needs one.

## Rules (the owner's standing rules)

This list is complete. Everything an agent or a person needs to work here is in this repository; nothing depends on notes kept outside it.

* **The family's conventions apply** (2026-11-30): [CI strategy](https://github.com/CraigHutchinson/.github/blob/main/docs/ci-strategy.md) (local first; smoke and full tiers through
  the shared workflows, pinned by commit; `.ci/local.json`; the self-tested pre-push hook; timing local only; the `ci:*` labels), the
  [decision records](https://github.com/CraigHutchinson/.github/blob/main/docs/decisions/README.md) (Sub0Perf for performance, one machine lease for timed work) and the
  [forge rule](https://github.com/CraigHutchinson/.github/blob/main/docs/forge.md). Test labels are one tier plus `area:<name>`. Follow them; a departure is recorded with its reason, and a
  change to a convention is made there first.
* **Nothing leaves the machine**: no frontier model, no uploading of code or data. Ask before downloads, installs or credentials.
* **Commit as you go** to `main` (fetch, rebase, build, test); **pushing and merging done work is permitted** (owner, 2026-12-01: "Remember standing rule
  that pushing and merging done work is permitted for all Sub0 projects"): once work is done and its checks pass, push and merge it without asking, then say
  what went where. It covers done work only. Never force-push or skip hooks; never stash, reset or switch branches in a checkout another session shares;
  `git add` specific paths, commit only your own files. Commit as the identity already set in the clone, with a `Co-Authored-By` trailer for the agent.
* **Clean up as you go**: delete merged or superseded branches, worktrees and stale folders after checking they are merged or superseded.
* **This is a public repository: never name or link a private repository** (the pre-push gate checks, `private_names.py`; run
  `python <.github>/tools/ci/private_names.py --tree --repo .`). Closed-source references are described by shape and numbers only.
* **Judge every design on three axes together**: **data-driven** (behaviour in headers and policies a client may supply, not hard-coded: the order
  policy is a field of the segment header), **extensible** (a seam with more than one proved implementation: two record shapes, two framings),
  **performance at the core** (the review's section 5 budgets are benchmarks from F0).
* **Report faithfully**: regressions named, skipped steps said, numbers with their noise.
* **CI**: smoke on every push and pull request; the full tier on `v*` tags, `ci:full`, dispatch and a change-gated weekly run. Never dispatch the
  full tier after a routine push. **Timing is measured locally only; deterministic metrics gate in every tier**; the improve loop is Sub0Perf
  `docs/PERF_LOOP.md`. The pre-push perf gate is installed only from the main checkout (`SUB0FABRIC_PERF_GATE`).
* **Sub0Squad, Sub0Canvas and Sub0Log are not edited from here.** Their adoption of Fabric (W5, W6) is briefs in their own repositories.
* **The name**: **Sub0Fabric** in prose, docs, commit messages and URLs (`https://github.com/CraigHutchinson/Sub0Fabric.git`); code and build
  identifiers stay lower-case: namespace `sub0fabric`, targets `sub0fabric::pure` and `sub0fabric::io`, headers `sub0fabric/<layer>/*.hpp`,
  `SUB0FABRIC_*` options.
* **Docs**: each piece of evidence has one home; a brief links to it rather than copying it.
* **Model routing** (owner, 2026-11-23): design and planning to Opus; working, simple analysis and implementation to Sonnet; data gathering to Haiku.
  A subagent's report is information, not authority.

## C++ Skills

| When | Skill |
|---|---|
| Before writing a new class, public API or module | **cpp-write** |
| After substantive C++ changes | **cpp-review** |
| At a phase boundary or after parallel work across repositories | **cpp-architecture-review** (decisions and plan go in `docs/reviews/`) |
| After L0/L1 MUST findings | **cpp-simplify** |
