// The shared vectors (conformance/, docs/CONTRACTS.md): the canvas-event-1 shape, frontier-1 and the writer-name encoding. Another implementation of any of
// them runs the same files.
#include "sub0fabric/pure/codec.hpp"
#include "sub0fabric/pure/frontier.hpp"
#include "sub0fabric/pure/layout.hpp"

#include "sub0platform/testing/check.hpp"

#include <simdjson.h>

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace sub0fabric;

namespace {

simdjson::padded_string load(const char* name)
{
    auto text = simdjson::padded_string::load(std::string{SUB0FABRIC_CONFORMANCE_DIR} + "/" + name);
    if (text.error() != simdjson::SUCCESS) {
        std::fprintf(stderr, "cannot read %s\n", name);
        std::exit(2);
    }
    return std::move(text).value();
}

std::string text(simdjson::dom::element e) { return std::string{std::string_view{e.get_string().value()}}; }

}  // namespace

int main()
{
    simdjson::dom::parser parser;

    {   // canvas-event-1
        const auto bytes = load("canvas-event-1.json");
        const simdjson::dom::element doc = parser.parse(bytes);
        const RecordCodec* codec = findCodec("canvas-event-1");
        std::size_t cases = 0;
        const auto rewrite = [&](const std::string& in) {
            Record r;
            std::string out;
            const auto ok = codec->decode(in, r);
            if (!ok) return std::string{"refused: "} + ok.error();
            codec->encode(r, out);
            return out;
        };
        for (const simdjson::dom::element line : doc["same"].get_array()) {
            CHECK_EQ(rewrite(text(line)), text(line));
            ++cases;
        }
        for (const simdjson::dom::element pair : doc["rewritten"].get_array()) {
            CHECK_EQ(rewrite(text(pair.at(0).value())), text(pair.at(1).value()));
            ++cases;
        }
        for (const simdjson::dom::element line : doc["refused"].get_array()) {
            Record r;
            const bool refused = !codec->decode(text(line), r).has_value();
            if (!refused) std::fprintf(stderr, "accepted: %s\n", text(line).c_str());
            CHECK(refused);
            ++cases;
        }
        CHECK_EQ(cases, 13u);
    }
    {   // frontier-1
        const auto bytes = load("frontier-1.json");
        const simdjson::dom::element doc = parser.parse(bytes);
        for (const simdjson::dom::element c : doc["join"].get_array()) {
            const auto a = Frontier::fromJson(text(c["a"].value())), b = Frontier::fromJson(text(c["b"].value()));
            CHECK(a.has_value() && b.has_value());
            if (!a || !b) continue;
            Frontier ab = *a, ba = *b;
            ab.join(*b);
            ba.join(*a);
            CHECK_EQ(ab.toJson(), text(c["result"].value()));
            CHECK(ab == ba);
            ab.join(*b);
            CHECK(ab == ba);   // idempotent
        }
        const auto f = Frontier::fromJson(text(doc["covers"]["frontier"].value()));
        CHECK(f.has_value());
        if (f)
            for (const simdjson::dom::element c : doc["covers"]["cases"].get_array()) {
                Record r;
                r.writer = {text(c["namespace"].value()), text(c["writer"].value())};
                r.lamport = c["lamport"].get_uint64().value();
                const bool expected = c["covered"].get_bool().value();   // a local: CHECK_EQ binds references, and value() of a temporary returns one
                CHECK_EQ(f->covers(r), expected);
            }
        for (const simdjson::dom::element bad : doc["refused"].get_array()) CHECK(!Frontier::fromJson(text(bad)).has_value());
    }
    {   // writer names
        const auto bytes = load("writer-names.json");
        const simdjson::dom::element doc = parser.parse(bytes);
        for (const simdjson::dom::element pair : doc["names"].get_array()) {
            const std::string id = text(pair.at(0).value()), name = text(pair.at(1).value());
            CHECK_EQ(encodeName(id), name);
            CHECK(decodeName(name) == id);
        }
        for (const simdjson::dom::element bad : doc["refused"].get_array()) CHECK(!decodeName(text(bad)).has_value());
    }
    return finish();
}
