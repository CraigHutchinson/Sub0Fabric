// The log contract (sub0fabric/testing/log_contract.hpp; docs/CONTRACTS.md section 3) on the reference log and on the directory store: per-writer frames,
// frames that roll after every record or two, and the `lines` framing. A backend elsewhere runs the same function.
#include "sub0fabric/io/store.hpp"
#include "sub0fabric/testing/log_contract.hpp"

#include "helpers.hpp"

#include "sub0platform/testing/check.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>

using namespace sub0fabric;
using namespace sub0fabric::io;
namespace fs = std::filesystem;

namespace {

/// The directory store as a contract backend: one writer object per stream, kept open until `reopen`, and a reader made for each read.
class DirectoryLog
{
public:
    DirectoryLog(fs::path root, WriterOptions options) : root_(std::move(root)), options_(std::move(options)) {}

    std::expected<void, std::string> append(const WriterId& writer, std::span<Record> batch)
    {
        auto it = writers_.find(writer);
        if (it == writers_.end()) {
            auto opened = StoreWriter::open(root_, writer, options_);
            if (!opened) return std::unexpected(opened.error());
            it = writers_.emplace(writer, std::make_unique<StoreWriter>(std::move(*opened))).first;
        }
        auto appended = it->second->appendBatch(batch);
        if (!appended) return std::unexpected(appended.error());
        return {};
    }

    std::expected<std::vector<Record>, std::string> read(const Cursor& cursor)
    {
        auto reader = StoreReader::open(root_);
        if (!reader) return std::unexpected(reader.error());
        auto stream = reader->since(cursor);
        if (!stream) return std::unexpected(stream.error());
        std::vector<Record> out;
        for (Record r;;) {
            auto got = (*stream)->next(r);
            if (!got) return std::unexpected(got.error());
            if (!*got) break;
            out.push_back(r);
        }
        return out;
    }

    void reopen() { writers_.clear(); }

private:
    fs::path root_;
    WriterOptions options_;
    std::map<WriterId, std::unique_ptr<StoreWriter>> writers_;
};

void report(const char* backend, const std::vector<std::string>& broken)
{
    for (const std::string& clause : broken) std::fprintf(stderr, "%s breaks %s\n", backend, clause.c_str());
}

}  // namespace

int main()
{
    const fs::path root = makeTempDir("contract");
    int made = 0;
    const auto directory = [&](WriterOptions options) {
        return [&, options] { return DirectoryLog(root / std::to_string(++made), options); };
    };

    {
        const auto broken = sub0fabric::testing::checkLogContract([] { return sub0fabric::testing::ReferenceLog{}; });
        report("the reference log", broken);
        CHECK(broken.empty());
    }
    {
        const auto broken = sub0fabric::testing::checkLogContract(directory({}));
        report("the directory store", broken);
        CHECK(broken.empty());
    }
    {
        WriterOptions rolling;
        rolling.maxSegmentBytes = 200;
        const auto broken = sub0fabric::testing::checkLogContract(directory(rolling));
        report("the directory store, rolling", broken);
        CHECK(broken.empty());
    }
    {
        WriterOptions lines;
        lines.framing = Framing::lines;
        const auto broken = sub0fabric::testing::checkLogContract(directory(lines));
        report("the directory store, lines", broken);
        CHECK(broken.empty());
    }

    {   // L11, the directory store's crash atomicity, `prefix`: cut the segment at every byte of its last batch, and what is read is a leading part of what
        // was appended, never a record without the ones before it.
        const fs::path base = root / "torn";
        const fs::path segment = base / "contract" / "a" / "seg-000001.s0f";
        const WriterId writer{"contract", "a"};
        std::uint64_t beforeBatch = 0, whole = 0;
        {
            DirectoryLog log(base, {});
            std::vector<Record> first{sub0fabric::testing::detail::contractRecord(1)};
            CHECK(log.append(writer, std::span<Record>{first}).has_value());
            beforeBatch = fs::file_size(segment);
            std::vector<Record> batch{sub0fabric::testing::detail::contractRecord(2), sub0fabric::testing::detail::contractRecord(3),
                                      sub0fabric::testing::detail::contractRecord(4)};
            CHECK(log.append(writer, std::span<Record>{batch}).has_value());
            whole = fs::file_size(segment);
        }
        std::size_t shortest = 4, longest = 0;
        bool prefixes = whole > beforeBatch;
        for (std::uint64_t size = whole; size >= beforeBatch && prefixes; --size) {
            fs::resize_file(segment, size);
            DirectoryLog log(base, {});
            const auto got = log.read(Cursor{});
            prefixes = got.has_value() && !got->empty();
            if (!prefixes) break;
            for (std::size_t i = 0; i < got->size(); ++i) prefixes = prefixes && (*got)[i].lamport == i + 1;
            shortest = std::min(shortest, got->size());
            longest = std::max(longest, got->size());
        }
        CHECK(prefixes);
        CHECK_EQ(shortest, 1u);
        CHECK_EQ(longest, 4u);
    }

    removeTree(root);
    return finish();
}
