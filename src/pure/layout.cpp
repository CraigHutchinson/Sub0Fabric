#include "sub0fabric/pure/layout.hpp"

#include <charconv>
#include <format>

namespace sub0fabric {

namespace {

bool plain(char c) noexcept { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; }

/// A name Windows keeps for a device, whatever the directory: it cannot be a file or a folder there.
bool reservedName(std::string_view name) noexcept
{
    if (name == "con" || name == "prn" || name == "aux" || name == "nul") return true;
    return name.size() == 4 && (name.starts_with("com") || name.starts_with("lpt")) && name[3] >= '0' && name[3] <= '9';
}

int hexValue(char c) noexcept
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

std::string escaped(char c) { return std::format("_{:02x}", static_cast<unsigned>(static_cast<unsigned char>(c))); }

}  // namespace

std::string encodeName(std::string_view id)
{
    if (id.empty()) return "_";
    std::string out;
    out.reserve(id.size());
    for (const char c : id) {
        if (plain(c)) out.push_back(c);
        else out += escaped(c);
    }
    if (reservedName(out)) out = escaped(out.front()) + out.substr(1);
    return out;
}

std::expected<std::string, std::string> decodeName(std::string_view name)
{
    if (name == "_") return std::string{};
    std::string out;
    for (std::size_t i = 0; i < name.size(); ++i) {
        if (name[i] != '_') { out.push_back(name[i]); continue; }
        if (i + 2 >= name.size()) return std::unexpected("truncated escape in a name");
        const int hi = hexValue(name[i + 1]), lo = hexValue(name[i + 2]);
        if (hi < 0 || lo < 0) return std::unexpected("bad escape in a name");
        out.push_back(static_cast<char>(hi * 16 + lo));
        i += 2;
    }
    // One id has one name: any other spelling is not a name this library made.
    if (name.empty() || encodeName(out) != name) return std::unexpected("not the encoding of any id");
    return out;
}

std::string segmentFileName(std::uint64_t index) { return std::format("seg-{:06}.s0f", index); }

std::optional<std::uint64_t> parseSegmentFileName(std::string_view name) noexcept
{
    constexpr std::string_view kPrefix = "seg-", kSuffix = ".s0f";
    if (name.size() <= kPrefix.size() + kSuffix.size() || !name.starts_with(kPrefix) || !name.ends_with(kSuffix)) return std::nullopt;
    const std::string_view digits = name.substr(kPrefix.size(), name.size() - kPrefix.size() - kSuffix.size());
    std::uint64_t n = 0;
    const auto [end, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), n);
    if (ec != std::errc{} || end != digits.data() + digits.size() || n == 0) return std::nullopt;
    return n;
}

}  // namespace sub0fabric
