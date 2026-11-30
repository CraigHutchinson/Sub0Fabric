#include "sub0fabric/pure/frontier.hpp"

#include "json_util.hpp"

#include <format>

namespace sub0fabric {

std::uint64_t Frontier::seen(const WriterId& writer) const
{
    const auto it = writers_.find(writer);
    return it == writers_.end() ? 0 : it->second;
}

bool Frontier::covers(const Record& r) const { return r.lamport != 0 && r.lamport <= seen(r.writer); }

void Frontier::note(const Record& r) { raise(r.writer, r.lamport); }

void Frontier::raise(const WriterId& writer, std::uint64_t lamport)
{
    if (lamport == 0) return;
    std::uint64_t& held = writers_[writer];
    if (lamport > held) held = lamport;
}

void Frontier::join(const Frontier& other)
{
    for (const auto& [writer, lamport] : other.writers_) raise(writer, lamport);
}

std::string Frontier::toJson() const
{
    // As Cursor::toJson: the array by hand around one small object per writer.
    std::string text = R"({"format":"frontier-1","writers":[)";
    bool first = true;
    for (const auto& [writer, lamport] : writers_) {
        json::Writer m;
        m.beginObject().kv("namespace", writer.ns).kv("writer", writer.writer).kv("lamport", static_cast<std::int64_t>(lamport)).endObject();
        if (!first) text += ',';
        first = false;
        text.append(m.view());
    }
    text += "]}";
    return text;
}

std::expected<Frontier, std::string> Frontier::fromJson(std::string_view text)
{
    Frontier out;
    bool formatOk = false, haveWriters = false;
    try {
        json::ParseSession session;
        auto doc = session.iterate(text);
        simdjson::ondemand::object obj = doc.get_object();
        for (auto field : obj) {
            const std::string_view key = field.unescaped_key();
            auto value = field.value();
            if (key == "format") {
                std::string_view f = value.get_string();
                formatOk = f == "frontier-1";
            } else if (key == "writers") {
                haveWriters = true;
                for (auto item : value.get_array()) {
                    WriterId id;
                    std::uint64_t lamport = 0;
                    bool haveWriter = false;
                    for (auto f : item.get_object()) {
                        const std::string_view k = f.unescaped_key();
                        auto v = f.value();
                        if (k == "namespace") { std::string_view s = v.get_string(); id.ns.assign(s); }
                        else if (k == "writer") { std::string_view s = v.get_string(); id.writer.assign(s); haveWriter = true; }
                        else if (k == "lamport") lamport = v.get_uint64();
                    }
                    if (!haveWriter || lamport == 0) return std::unexpected("a frontier entry needs a writer and a lamport value of at least 1");
                    out.raise(id, lamport);
                }
            }
        }
    } catch (const simdjson::simdjson_error& e) {
        return std::unexpected(std::format("not a frontier: {}", e.what()));
    }
    if (!formatOk) return std::unexpected("not a frontier-1 text (format member missing or different)");
    if (!haveWriters) return std::unexpected("a frontier-1 text needs a writers list");
    return out;
}

}  // namespace sub0fabric
