# Contracts

The contracts Sub0Fabric shares with the projects built on it (settled 2026-11-30). This is their one home: another repository links here and does not restate
them. Each clause has an id that tests and reviews cite. Changing a clause or a vector is a design change: name it in the commit, and tell the owners of the
other implementations.

## 1. Who owns what

**The rule: Sub0Fabric owns everything a reader needs without knowing what a record means. The domain owns meaning.** Fabric never interprets a payload and
knows no domain's kinds. The machinery of folding a log, or of projecting it, may come to Fabric (D2, D11) once a second domain needs it; the kinds and what
they do to state stay with the domain. A domain does not define its own cursor, stream naming, store behaviour or request envelope. Where a domain's core may
not link Fabric (Sub0Canvas's does not), it implements the contract there and proves it with the shared vectors and suite.

| concern | owner | not the owner's |
|---|---|---|
| record bytes of a shape, framing, torn tails, positions, merge order, both cursors, stream names, store behaviour, the request envelope | Sub0Fabric | what a record means |
| record kinds and payloads, the fold into state, who a writer is, which clock value it stamps (to rule W2), subscriptions, operation names and their payloads | the domain (Sub0Canvas for `canvas-event-1`, Sub0Squad for `journal-1`) | bytes, cursors, stores |
| files, appending, locks, processes, sockets | Sub0Platform | anything about records |
| measuring | Sub0Perf | linked into no product |

`journal-1` is Sub0Squad's file as it already was: its bytes and its torn-tail behaviour are frozen, and Fabric keeps them ([DESIGN.md](DESIGN.md)).

### Fabric's modules

Each module has one responsibility. `cmake/CheckLayers.cmake` (test `layering`) holds the dependency rules; the test column is where the responsibility is
proved.

| module | layer | owns | does not | proved by |
|---|---|---|---|---|
| `record`, `codec` | pure | one record's bytes, per shape | positions; a kind's meaning | `test_codec`, `test_conformance` |
| `segment` | pure | framing, checksums, torn and corrupt | files | `test_segment` |
| `order` | pure | order policies, the streaming merge | removing duplicates | `test_order` |
| `cursor` | pure | `cursor-1`: positions in one store | anything written into a record | `test_order`, `test_contract` |
| `frontier` | pure | `frontier-1`: what a reader has seen | stores and positions | `test_conformance` |
| `index`, `layout`, `crc32c` | pure | the sparse index, names, the checksum | I/O | `test_order`, `test_conformance` |
| `store` | io | directory streams: lock, append, durability, recovery, `since` | what records mean | `test_store`, `test_contract` |
| `journal1` | io | Sub0Squad's `Journal` API over the store | new journal behaviour | `test_journal1` |
| `testing/log_contract` | test support | section 3 as code, and the reference log | I/O; any layer but pure | `test_contract` |

Not built: the git ref store (section 6), the protocol and projection (section 7), the transports. Each arrives as its own module, in a layer above those it
uses, and adds no dependency to `pure`.

## 2. Records

* **R1.** The unit every backend shares is the record's bytes: one JSON object of a named shape. A backend chooses its framing and never re-encodes a record
  differently.
* **R2.** A payload, and the members a reader does not know, are kept and written back byte for byte (in a shape that keeps unknown members: `canvas-event-1`
  does, `journal-1` ignores them as Sub0Squad's reader did).
* **R3.** A shape's cases are data in [conformance/](../conformance/README.md), and every implementation of the shape runs them.

## 3. The log

A **store** holds at most one **stream** per writer. A **writer** is `{namespace, writer}`.

* **W1.** One **writer** is one process at a time. The directory store enforces it per stream with a lock; a ref store refuses a lost update with
  compare-and-swap. Neither sees a writer's other store: where one writer writes two (C5), the producer holds **one lock for the writer across both**, or two
  processes can each write one store with the same clock value and break W2. No two machines use one writer id; minting ids is the domain's job.
* **W2.** In a shape ordered by `lamport`, a writer's value is at least 1 and **strictly increases along its stream, and across every store that writer writes
  to**. The producer is responsible: a store does not check it, and a merge only counts a stream that goes backwards. A frontier (section 4) is only sound
  under this rule, and a repeated value makes two records one.
* **W3.** A record's identity across stores is `(writer, lamport)`. A position (`seq`) identifies a record within one stream of one store only.

The clauses a backend is tested against, by `checkLogContract` ([log_contract.hpp](../include/sub0fabric/testing/log_contract.hpp)):

| id | clause |
|---|---|
| L0 | a new store reads as empty |
| L1 | an empty batch changes nothing |
| L2 | each writer appends batches to its own stream, and a batch keeps its order |
| L3 | a read from the start is every record once, merged by the order policy |
| L4 | a writer's positions are 1, 2, 3 ... with no gap, and every record read carries its writer |
| L5 | `since(cursor)` is exactly the records not yet consumed, from any point, including ones appended later |
| L6 | a record that sorts below what was already consumed, from another writer, is still delivered |
| L7 | a batch the writer refuses writes none of its records, then or later; the writer stays usable and no position is spent |
| L8 | a cursor ahead of the store (more of a stream than it holds, or a stream it does not hold) is an error, never an empty read (a damaged stream reports its damage instead) |
| L9 | payload and unknown members survive a reopen byte for byte, and a reopened stream continues at the next position |

Clauses a backend proves with its own tests, because a generic suite cannot reach them:

| id | clause | directory store |
|---|---|---|
| L10 | after a failed **write** (not a refusal) what the stream holds is unknown: the writer refuses further work until reopened, nothing it had not written is written later, and the caller can tell a failure from a refusal (`failed()`) | built; **not yet tested** (needs fault injection) |
| L11 | a backend **declares** its crash atomicity for a batch: `whole` (all or none) or `prefix` (a leading part). No backend leaves a hole or reorders | `prefix`, cut at every byte (`test_contract`) |
| L12 | a backend declares its durability | a policy: per record, per batch (default), per interval (`test_store`) |
| L13 | reading never changes a store; a torn tail is not an error; damage is reported after the records before it | `test_store`, `test_segment` |

A consumer that needs a batch to be all or nothing across a crash (a reply and the link that places it) must use a `whole` backend, or make the later record
harmless without the earlier one.

## 4. Two cursors

They answer different questions and are not interchangeable.

| | `cursor-1` (`Cursor`) | `frontier-1` (`Frontier`) |
|---|---|---|
| question | where do I resume reading **this store**? | which records has this **reader seen**? |
| holds | per writer, records consumed (a position) | per writer, the highest `lamport` seen |
| valid for | the store that issued it | any store or view holding those writers' records |
| written into a record | never | yes: an acknowledgement |
| after a conversion, a re-segmentation or a move to another backend | void | holds |
| used for | tailing a store, a transport's resume token over one store | inboxes, acknowledgements, a resume token over a merged view |

* **C1.** A frontier covers a record when the record's `lamport` is at least 1 and no higher than the frontier's value for its writer.
* **C2.** Frontiers join by taking the higher value per writer: commutative, associative and idempotent, so acknowledgements made on two devices combine in
  any order.
* **C3.** A frontier is sound only under W2, and only if what a reader holds of a writer has **no gap below its highest value**: of each stream it reads, a
  prefix (L11 and a ref store's history give this), and, where it reads two stores of one writer, a **consistent cut** of them. Reading one store and then the
  other is not a cut: a record can land in the first after it was read and before a later one in the second is. A reader takes the cut by reading where both
  stores end, reading again, and using the ends only when the two readings agree (streams only grow, so both held at one instant), or by holding the writer's
  lock.
* **C4.** A frontier issued with a filtered answer (an inbox) is of **all** the records the issuer held when it answered, not only the ones that matched. An answer
  given in pages carries it **with the last page only**, since a reader that acknowledged an earlier page's frontier would mark records it was never sent as
  seen; and a page token is refused (`gone`, E6) once the issuer holds more than when the first page was cut.
* **C5.** One writer may have streams in two stores (a shared one and a private one). Each store has its own `cursor-1`; one frontier covers both, by W2.

**Known limit.** If records are lost after a reader saw them (power lost before a flush, in a store whose durability allows it), the writer reuses their
positions and lamport values, and a cursor or frontier made from the lost records can hide the replacements. L8 catches a cursor only while the stream is
still shorter. A reader whose cursor must survive power loss reads only from writers that flush what they publish (`perRecord`, or `appendBatch`).

## 5. Stream names

One encoding for a namespace or writer id, whether it names a folder or a git ref component: bytes in `[a-z0-9-]` stand; every other byte (upper case, `_`,
`.`, `/` included) is `_` and two lower-case hex digits; the empty id is `_`; a name Windows reserves (`con`, `aux`, `com1` ...) has its first byte escaped.
So no id adds depth to a path, and two ids never differ by case only. A name too long for the
file system is refused when the stream is opened. Vectors: [writer-names.json](../conformance/writer-names.json).

## 6. Backends

| backend | framing | L11 | status |
|---|---|---|---|
| directory store, `frames` | checksummed frames after a header, rolling | `prefix` | built |
| directory store, `lines` | one record a line (`journal-1`'s file) | `prefix` | built |
| git ref store, `fabric-ref-1` | below | `whole` | built in Sub0Canvas `app/`; moves here later (F3) |

A domain's older file of its own is not a backend. Sub0Canvas's `canvas-events-1` file (a header line, then records) is converted once into a store, by a
converter Sub0Canvas owns, and then retired; Fabric grows no reader for it.

### `fabric-ref-1`

* A store is a **ref prefix**. A stream is the ref `<prefix>/<namespace>/<writer>`, both encoded by section 5, at exactly that depth.
* Each appended batch is one commit, whose parent is the previous tip (none for the first). A commit with two parents is damage. The ref moves by
  compare-and-swap, so it moves forward only and pushes and fetches without force. A swap that loses is a **refusal** (L7): the producer reads again and
  stamps again before it retries.
* A commit's author and committer are the fixed tool identity `sub0fabric <tool@sub0fabric.invalid>`, never a person's name or address: the commits may be
  published.
* An implementation that runs git as a process removes the inherited variables that name a repository, an index or an object store (`GIT_DIR`,
  `GIT_WORK_TREE`, `GIT_COMMON_DIR`, `GIT_INDEX_FILE`, `GIT_OBJECT_DIRECTORY`, `GIT_ALTERNATE_OBJECT_DIRECTORIES`, `GIT_NAMESPACE`, `GIT_PREFIX`): a git
  hook exports them, they win over `-C`, and a write would land in another repository.
* The commit's tree holds two files:
  * `segment.json`: `{"format":"fabric-ref-1","shape":..,"order":..,"writer":{"namespace":..,"writer":..},"first":N,"meta":{..}}`. `first` is the 0-based
    position of the commit's first record: the parent's `first` plus the parent's record count, 0 for the first commit. `meta` is optional and belongs to the
    domain; a reader takes the tip's. It holds nothing the writer did not choose to publish.
  * `records.ndjson`: one or more records, each ended by `\n`. A line that is not a record, or a missing final newline, is damage: a commit is whole, so
    there is no torn tail.
* `since(cursor)` walks from the tip back to the first commit that `first` shows is wholly consumed.
* A shared and a never-pushed namespace are **two stores** (two prefixes), not two streams in one (C5).

## 7. The request envelope

For every JSON request and response protocol over a log (`query-1`, `review-1`, and what Fabric's protocol wave lifts). **Specified here; not yet built in
Fabric.** The reference implementation is Sub0Canvas's `envelope` module, which its `query-1` and `review-1` use.

* **E1.** A request is one JSON object. `op` is required; `schema`, if present, names the protocol; `id` (a string or a whole number) is echoed.
* **E2.** A response carries `schema`, `ok`, `op` and `id` (when the request got that far), and `at`, the position it was computed at; then either the
  payload or `error{code, field, message}`. Never an exception, never an empty reply.
* **E3.** Reserved codes: `bad-request`, `unsupported-schema`, `unknown-op`, `unknown-field`, `not-found`, `bad-cursor`, `not-available`, `gone`,
  `too-large`. A protocol may add codes of its own and gives a reserved one no other meaning.
* **E4.** Bounds are policy data. A clamped limit is reported.
* **E5.** What an unknown request member gets is policy: ignore, echo its name (the default) or reject.
* **E6.** A page token is opaque and good only with the server that issued it. A server that cannot resume from it without skipping or repeating answers
  `bad-cursor` or `gone`.
* **E7.** A resume token for a stream of records is `cursor-1` over one store, or `frontier-1` over a merged view. It is **never an offset into a merged
  order**: a late record shifts every offset after it.

Operation names, their members and their payloads belong to each protocol's owner.

## 8. Where each implementation stands

| implementation | repository | passes | does not yet |
|---|---|---|---|
| `canvas-event-1` codec | Sub0Fabric | R1 to R3 | |
| Canvas's event codec | Sub0Canvas | the 13 cases of `canvas-event-1.json`, in its own tests | |
| reference log | Sub0Fabric | L0 to L9 | |
| directory store (frames, rolling, lines) | Sub0Fabric | L0 to L9, L11 to L13 | a test of L10 |
| `Frontier` | Sub0Fabric | `frontier-1.json`, C1, C2 | |
| Sub0Canvas's git ref store | Sub0Canvas | `checkLogContract` as a `whole` backend, `writer-names.json` | |
| Sub0Canvas's `MemoryLog` | Sub0Canvas | `checkLogContract` through a test adapter | |
| Sub0Canvas's `FileLog` | Sub0Canvas | | L7, L10 and L11: its append cannot report a refusal; it is converted away from (A7) |
| Sub0Canvas's inbox (`sub.ack@2`) | Sub0Canvas | `frontier-1.json`, C1 to C5; a late record is delivered once | |
| `query-1` | Sub0Canvas | E1 to E5 | E7: `events` over the store pages by offset into the merged order |
| `review-1` | Sub0Canvas | E1 to E6, C4 | |

The work that closes the last column is in [BACKLOG.md](BACKLOG.md), "Adoption plan".
