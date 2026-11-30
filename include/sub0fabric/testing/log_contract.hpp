#pragma once
/// @file log_contract.hpp
/// The log contract as a test any backend can run (docs/CONTRACTS.md section 3): Fabric's directory store runs it, and so does a backend that lives in
/// another repository (Sub0Canvas's logs and its git-ref store). It depends on the pure layer only and on no test framework: it returns the clauses a
/// backend broke, each starting with its clause id, so an empty result is a pass.
///
/// A backend is anything with:
///
///     std::expected<void, std::string> append(const WriterId&, std::span<Record>);   // one batch on that writer's stream
///     std::expected<std::vector<Record>, std::string> read(const Cursor&);          // every record after the cursor, in the stream's order policy
///     void reopen();                                                                // drop every open writer and reader; the next call starts afresh
///
/// The factory makes a backend over a new, empty store whose records are `canvas-event-1` ordered by `lamport`.

#include "sub0fabric/pure/cursor.hpp"
#include "sub0fabric/pure/order.hpp"
#include "sub0fabric/pure/record.hpp"

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <map>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace sub0fabric::testing {

template <class T>
concept LogBackend = requires(T& backend, const WriterId& writer, std::span<Record> batch, const Cursor& cursor) {
    { backend.append(writer, batch) } -> std::same_as<std::expected<void, std::string>>;
    { backend.read(cursor) } -> std::same_as<std::expected<std::vector<Record>, std::string>>;
    backend.reopen();
};

/// The reference implementation: the contract in the fewest lines. A backend that disagrees with it on any clause is wrong, or the contract is.
class ReferenceLog
{
public:
    std::expected<void, std::string> append(const WriterId& writer, std::span<Record> batch)
    {
        for (const Record& r : batch)
            if (r.writer != WriterId{} && r.writer != writer) return std::unexpected("record belongs to another writer");
        std::vector<Record>& stream = streams_[writer];
        for (Record& r : batch) {
            r.writer = writer;
            r.seq = stream.size() + 1;
            stream.push_back(r);
        }
        return {};
    }

    std::expected<std::vector<Record>, std::string> read(const Cursor& cursor)
    {
        for (const auto& [writer, position] : cursor.positions()) {
            const auto it = streams_.find(writer);
            if (it == streams_.end() || position > it->second.size()) return std::unexpected("cursor is ahead of the store");
        }
        std::vector<Record> out;
        for (const auto& [writer, stream] : streams_)
            for (std::size_t i = static_cast<std::size_t>(cursor.position(writer)); i < stream.size(); ++i) out.push_back(stream[i]);
        const OrderPolicy* order = findOrderPolicy("lamport");
        std::ranges::stable_sort(out, [order](const Record& a, const Record& b) { return order->less(a, b); });
        return out;
    }

    void reopen() {}

private:
    std::map<WriterId, std::vector<Record>> streams_;
};

namespace detail {

inline Record contractRecord(std::uint64_t lamport, std::string payload = "{}")
{
    Record r;
    r.kind = "contract.note@1";
    r.lamport = lamport;
    r.subject = "s" + std::to_string(lamport);
    r.payload = std::move(payload);
    return r;
}

/// The lamport values read, in order: what the clauses compare.
inline std::vector<std::uint64_t> lamports(const std::vector<Record>& records)
{
    std::vector<std::uint64_t> out;
    out.reserve(records.size());
    for (const Record& r : records) out.push_back(r.lamport);
    return out;
}

}  // namespace detail

/// Run every clause against backends made by `make` (a new empty store each call). The result is empty on a pass.
template <class Make>
    requires LogBackend<std::remove_cvref_t<decltype(std::declval<Make&>()())>>
[[nodiscard]] std::vector<std::string> checkLogContract(Make&& make)
{
    using detail::contractRecord;
    using detail::lamports;
    using Lamports = std::vector<std::uint64_t>;

    std::vector<std::string> broken;
    const auto expect = [&](bool ok, const char* clause) {
        if (!ok) broken.emplace_back(clause);
    };
    const WriterId a{"contract", "a"}, b{"contract", "b"};
    const auto put = [](auto& log, const WriterId& writer, std::initializer_list<std::uint64_t> values) {
        std::vector<Record> batch;
        for (const std::uint64_t v : values) batch.push_back(contractRecord(v));
        return log.append(writer, std::span<Record>{batch}).has_value();
    };
    const auto readAll = [](auto& log, const Cursor& cursor) { return log.read(cursor).value_or(std::vector<Record>{}); };

    {   // an empty store, and an empty batch
        auto log = make();
        auto got = log.read(Cursor{});
        expect(got.has_value() && got->empty(), "L0: a new store reads as empty");
        std::vector<Record> none;
        expect(log.append(a, std::span<Record>{none}).has_value() && readAll(log, Cursor{}).empty(), "L1: an empty batch changes nothing");
    }
    {   // positions, order, batch order, merge
        auto log = make();
        expect(put(log, a, {1, 4, 5}) && put(log, b, {2, 3}) && put(log, a, {7}), "L2: batches of two writers append");
        const auto all = readAll(log, Cursor{});
        expect(lamports(all) == Lamports{1, 2, 3, 4, 5, 7}, "L3: a read from the start is every record once, in the order policy");
        std::map<WriterId, std::uint64_t> next;
        bool dense = true;
        for (const Record& r : all) dense = dense && r.seq == ++next[r.writer] && (r.writer == a || r.writer == b);
        expect(dense, "L4: a writer's positions are 1, 2, 3 ... in its own order, and every record carries its writer");
    }
    {   // resume from every prefix of the merged read
        auto log = make();
        (void)put(log, a, {1, 4, 5});
        (void)put(log, b, {2, 3, 6});
        const auto all = readAll(log, Cursor{});
        bool rest = all.size() == 6;
        Cursor cursor;
        for (std::size_t consumed = 0; rest && consumed <= all.size(); ++consumed) {
            const auto got = readAll(log, cursor);
            rest = lamports(got) == lamports({all.begin() + static_cast<std::ptrdiff_t>(consumed), all.end()});
            if (consumed < all.size()) cursor.advance(all[consumed]);
        }
        expect(rest, "L5: read(cursor) is exactly the records not yet consumed, from every point");
        (void)put(log, b, {8});
        expect(lamports(readAll(log, cursor)) == Lamports{8}, "L5: a record appended after the cursor is delivered once");
    }
    {   // a late record: another writer's older event arrives after the reader has passed it
        auto log = make();
        (void)put(log, a, {1, 2, 9});
        Cursor cursor;
        for (const Record& r : readAll(log, cursor)) cursor.advance(r);
        (void)put(log, b, {3});
        expect(lamports(readAll(log, cursor)) == Lamports{3}, "L6: a record that sorts below what was consumed is still delivered");
    }
    {   // a rejected batch writes nothing, then or later
        auto log = make();
        (void)put(log, a, {1});
        std::vector<Record> batch{contractRecord(2), contractRecord(3)};
        batch[1].writer = b;   // not this stream's writer
        expect(!log.append(a, std::span<Record>{batch}).has_value(), "L7: a batch holding another writer's record is refused");
        expect(lamports(readAll(log, Cursor{})) == Lamports{1}, "L7: a refused batch writes none of its records");
        expect(put(log, a, {4}), "L7: the writer stays usable after a refusal");
        const auto after = readAll(log, Cursor{});
        expect(lamports(after) == Lamports{1, 4} && after.back().seq == 2, "L7: nothing of a refused batch appears with a later append, and no position is spent");
    }
    {   // a cursor that this store cannot have issued
        auto log = make();
        (void)put(log, a, {1, 2});
        Cursor ahead;
        ahead.set(a, 3);
        expect(!log.read(ahead).has_value(), "L8: a cursor ahead of its stream is an error, not an empty read");
        Cursor unknown;
        unknown.set({"contract", "nobody"}, 1);
        expect(!log.read(unknown).has_value(), "L8: a cursor naming a stream the store does not hold is an error");
    }
    {   // reopen, and the record's own bytes
        auto log = make();
        std::vector<Record> batch{contractRecord(1, R"({"n":1.5e-3,"big":12345678901234,"u":"é","q":"a\"b"})")};
        batch[0].extra = R"("future":{"a":[true,null]},"n":5)";
        const Record sent = batch[0];
        expect(log.append(a, std::span<Record>{batch}).has_value(), "L9: a record with unknown members appends");
        log.reopen();
        const auto got = readAll(log, Cursor{});
        expect(got.size() == 1 && got[0].payload == sent.payload && got[0].extra == sent.extra && got[0].kind == sent.kind && got[0].subject == sent.subject,
               "L9: after a reopen the payload and the unknown members are the bytes that were appended");
        expect(put(log, a, {2}) && readAll(log, Cursor{}).back().seq == 2, "L9: a reopened stream continues at the next position");
    }
    return broken;
}

}  // namespace sub0fabric::testing
