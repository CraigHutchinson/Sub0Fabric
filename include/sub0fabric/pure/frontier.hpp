#pragma once
/// @file frontier.hpp
/// A frontier: what a reader has seen, as the highest lamport value per writer (`frontier-1`; docs/CONTRACTS.md section 4). It is the cursor that may be
/// written into a record (an acknowledgement) and carried between stores, because it does not depend on how any store lays records out. A `Cursor` is the
/// other one: positions in one store, to resume reading it.
///
/// It holds only for records ordered by lamport, and rests on two rules of the contract: a writer's lamport strictly increases along its stream (and across
/// every store it writes to), and a replica holds a prefix of each stream. Under them "seen up to L" cannot hide a record of that writer that arrives later.

#include "sub0fabric/pure/record.hpp"

#include <cstdint>
#include <expected>
#include <map>
#include <string>
#include <string_view>

namespace sub0fabric {

class Frontier
{
public:
    /// The highest lamport value of `writer` seen; 0 for a writer never seen.
    [[nodiscard]] std::uint64_t seen(const WriterId& writer) const;
    /// True when `r` has been seen. A record without a lamport value (0) is never covered: a frontier says nothing about it.
    [[nodiscard]] bool covers(const Record& r) const;
    /// Note that `r` was seen: its writer's value becomes `r.lamport` when that is higher. Idempotent and monotone.
    void note(const Record& r);
    /// Raise `writer` to at least `lamport`.
    void raise(const WriterId& writer, std::uint64_t lamport);
    /// Everything either has seen: per writer, the higher value. Commutative, associative and idempotent, so acknowledgements made apart combine in any order.
    void join(const Frontier& other);
    /// Every writer with a value, ordered by writer.
    [[nodiscard]] const std::map<WriterId, std::uint64_t>& writers() const noexcept { return writers_; }
    [[nodiscard]] bool empty() const noexcept { return writers_.empty(); }

    /// The text form: `{"format":"frontier-1","writers":[{"namespace":..,"writer":..,"lamport":N},...]}`, ordered by writer so equal frontiers give equal bytes.
    [[nodiscard]] std::string toJson() const;
    /// Read a `frontier-1` text (a writer listed twice keeps the higher value). The error names the first problem.
    [[nodiscard]] static std::expected<Frontier, std::string> fromJson(std::string_view text);

    bool operator==(const Frontier&) const = default;

private:
    std::map<WriterId, std::uint64_t> writers_;
};

}  // namespace sub0fabric
