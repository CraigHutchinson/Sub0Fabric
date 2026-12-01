# Backlog

What is next, in order. The wave numbers (W1 to W7) are the plan Fabric began with; the decisions they build are in [DESIGN.md](DESIGN.md).

## Adoption plan

How the family comes to build on [CONTRACTS.md](CONTRACTS.md). Each package has one owning repository, which alone edits its own files; it names the module
it makes or changes and what proves it done. Sub0Canvas's briefs for its packages live in its own repository.

| id | owner | package: module | clauses | needs | done when |
|---|---|---|---|---|---|
| P1 | Sub0Platform, then each consumer | a release tag with the Windows compiler support, and every consumer pinning that tag (CPM takes the first declared, so two pins build one of them silently) | | | Canvas, Squad, LlmEngine and Fabric pin one tag, and a family check says so |
| A1 | Sub0Canvas | the request envelope as a module of its own, lifted out of `query-1` | E1 to E6 | | `query-1`'s bytes and metrics are unchanged and `review-1` can use the module |
| A2 | Sub0Canvas | one event codec, and its logs behind the contract | R1 to R3, L0 to L13 | P1 | its tests run `conformance/canvas-event-1.json` and `checkLogContract` (a test-only dependency on Fabric, by commit until F1) |
| A3 | Sub0Canvas | the git ref store, in `app/` first | `fabric-ref-1`, L, section 5 | A2 | it passes `checkLogContract` as a `whole` backend and `writer-names.json` |
| A4 | Sub0Canvas | `review-1` commands | E1 to E6 | A1 | its golden responses |
| A5 | Sub0Canvas | per-writer acknowledgement in the core | C1 to C5, W2 | A2 | it passes `frontier-1.json`, and the late event its tests pin as missed is delivered once |
| A6 | Sub0Canvas | `events` over the store resumes by frontier | E7 | A5 | a late event is neither repeated nor skipped between pages |
| F1 | Sub0Fabric | tag v0.1.0 | | A2 | the suite has passed from outside this repository, and L10 has a test |
| A7 | Sub0Canvas | `app/` on the directory store, with the one-time converter; `FileLog` retired | section 6 | F1, A5 | a converted document replays to the same snapshot, byte for byte |
| F2 | Sub0Fabric | W3: `protocol` and `projection` modules, lifting A1's envelope | E, D7, D11 | A1, A4, F1 | `query-1` and `review-1` golden tests pass over it |
| F3 | Sub0Fabric | W6: the git ref store moves here from Canvas, when a second consumer needs it (the family's forge rule) | `fabric-ref-1` | A3, F1 | the same suite passes and Canvas deletes its copy |

**Where it stands** (2026-12-01, in Sub0Canvas): A1, A3, A4 and A5 are built. Of A2 the codec, the vectors and the suite are in its tests; `FileLog` behind
the contract is left. The suite did not need P1: the tests compile Fabric's pure sources and link nothing else of it; P1 is still needed before a consumer
links Fabric. A5 was built before A4, so that `review-1` never shipped the single cursor. P1, A6, A7 and F1 to F3 are open.

P1 can start now. **A1 came before A4**, and A2's suite before A3: otherwise a second envelope or a second log contract is written first. Squad's
journal moving onto Fabric (W5) is its own repository's brief and needs F2's protocol for its portal, not for its journal.

## The next family milestone: the Canvas backbone, and its viewer

The next milestone (owner, 2026-12-01) is the [Canvas backbone](https://github.com/CraigHutchinson/Sub0Squad/blob/main/docs/sessions/canvas-backbone-adoption.md), which includes the Canvas viewer as the backbone of the portal view. What
bears on this repository is that viewer part, the [front door design](https://github.com/CraigHutchinson/Sub0Squad/blob/main/docs/sessions/canvas-front-door.md): Sub0Canvas's viewer becomes a shell that a
consumer extends with data and serves through a provider ([Sub0Canvas's work items](https://github.com/CraigHutchinson/Sub0Canvas/blob/main/docs/sessions/canvas-front-door.md)). Nothing of it is built. What it draws on here:

| What | From | Needed by its phase | Note |
|---|---|---|---|
| `events` resumes by frontier | A6 (Sub0Canvas) | F1, following a worker | every pin and cursor there is a `frontier-1`, never a position a server assigns |
| the provider's transport: concurrent, server-sent events whose event id resumes by frontier or cursor | W4, library items 2 and 5 | F1 | provisional: Sub0Squad makes its own server concurrent so that F1 does not wait, and replaces it with W4's. Revisit when that work starts |
| the transport's browser rules | W4 (the `http` module) | F1 | `Host` checked on **every** route, reads included; a token on every request, never handed out by an unauthenticated one; an exact, non-empty `Origin` on commands; no cookies; responses carry a content security policy for the served page |
| where `extension-1`, `view-spec-1` and the provider seam are defined | W7, the viewer shell | F1, before Sub0Canvas's extension registry | provisional: defined in Sub0Canvas and offered as W7's content, with no second definition. To be agreed against this contract set |
| deep links | W5's "a deep link from a portal row", D8 | no phase gate | **re-ordered** (owner): the shell comes first; deep links for sharing context stay open and reprioritised, not dropped (Sub0Canvas FD13) |

## Library items

| # | item | wave | note |
|---|---|---|---|
| 1 | Protocol and projection: the versioned query/event protocol and the field-allowlisted projection format, golden contract tests over an in-process transport | W3 | needs F0's `Record`, `Cursor`, `StoreReader::since`, `RecordCodec` registry (see RESUME.md, "What W3 and W4 need") |
| 2 | Transports: stdio JSON lines and native HTTP+SSE (the `http` module, review D10), K0 budgets | W4 | needs the in-memory live ring and `StoreReader::refresh` (below) |
| 3 | The read-only Sub0Log codec adapter (review D3): a Sub0Log segment read through the record seam, order policy `aligned-time` | W2 remainder | not in F0: the adapter is the third codec; the seam (`RecordCodec`, `OrderPolicy` registry) is ready |
| 4 | Sidecar sparse index, a disposable per-user cache keyed by segment id (review A19), so a cold `since(cursor)` does not scan the segment | F1 | F0 builds the index in memory on first open and extends it as the segment grows |
| 5 | Live fan-out: one in-memory ring of recent records shared by every subscriber, cursor-addressed | W4 | review section 5 |
| 6 | Rollover for the NDJSON framing (the journal-1 file is one segment; the frame framing rolls over at `maxSegmentBytes`) | F1 | needs a decision on how a line segment names its first position |
| 7 | The git-notes and SQLite proofs of concept (D9) against the store contract | W6 | the suite is built (`testing/log_contract.hpp`); the backends are not |
| 8 | Platform gap: a streaming, positional read (`readAt`) in Sub0Platform; the io layer uses `std::ifstream` for reads today | - | owner decides whether Platform grows it |
| 9 | Record views (`RecordView` with string_views into the frame buffer) for the zero-copy read path | F1 | F0 copies the strings into `Record`; the parse is already simdjson on-demand |
| 10 | A test of L10 (a failed write leaves the writer refusing, and nothing unwritten appears later) | F1 | needs a way to make an append or a flush fail |
| 11 | Benchmark controls: hand-written reference rows, so Sub0Perf can tell a changed environment from a changed library. Without them every row also has to clear three times the suite's own spread | F1 | on 2026-11-30 an unchanged row stood 29 % over its baseline and the commit before measured the same |
| 12 | Name baselines by platform specification, not by machine, as Sub0Canvas does (`tools/platform-id.mjs`) | - | the naming belongs in Sub0Perf, so that every repository gets it from one place |
