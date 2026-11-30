# Conformance vectors

Shared cases for the contracts of [docs/CONTRACTS.md](../docs/CONTRACTS.md), as data, so that every implementation of a contract is tested against the same
bytes, whatever repository it lives in. Sub0Fabric owns them; `tests/test_conformance.cpp` runs them here.

| file | contract | implementations that must pass |
|---|---|---|
| `canvas-event-1.json` | the record shape (section 2) | Sub0Fabric's codec; Sub0Canvas's event codec |
| `frontier-1.json` | the frontier (section 4) | Sub0Fabric's `Frontier`; Sub0Canvas's, when it has one |
| `writer-names.json` | the name encoding (section 5) | Sub0Fabric's `encodeName`; any backend that names streams |

A change to a vector is a change to a contract: say which in the commit, and tell the other implementations' owners.
