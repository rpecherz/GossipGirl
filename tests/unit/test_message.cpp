#include <doctest/doctest.h>

#include <exception>
#include <string>

#include "message.hpp"

TEST_CASE("Message serialize and deserialize round-trip") {
    SUBCASE("typical message") {
        Message original;
        original.content = "hello";
        original.recipient = "bob";

        const std::string encoded = serialize(original);
        const Message decoded = deserialize(encoded.data(), encoded.size());

        CHECK(decoded.content == original.content);
        CHECK(decoded.recipient == original.recipient);
    }

    SUBCASE("empty fields") {
        Message original;
        original.content = "";
        original.recipient = "";

        const std::string encoded = serialize(original);
        const Message decoded = deserialize(encoded.data(), encoded.size());

        CHECK(decoded.content.empty());
        CHECK(decoded.recipient.empty());
    }

    SUBCASE("special JSON characters and UTF-8") {
        Message original;
        original.content = "line1\n\"quoted\" \\ backslash \t zażółć gęślą jaźń";
        original.recipient = "alice/bob:42";

        const std::string encoded = serialize(original);
        const Message decoded = deserialize(encoded.data(), encoded.size());

        CHECK(decoded.content == original.content);
        CHECK(decoded.recipient == original.recipient);
    }

    SUBCASE("respects explicit buffer size boundary") {
        Message original;
        original.content = "bounded";
        original.recipient = "carol";

        const std::string encoded = serialize(original);
        const std::string padded = encoded + "GARBAGE_TRAILING_BYTES{{{";

        const Message decoded = deserialize(padded.data(), encoded.size());
        CHECK(decoded.content == original.content);
        CHECK(decoded.recipient == original.recipient);
    }
}

TEST_CASE("Message deserialize rejects invalid inputs") {
    SUBCASE("empty input") {
        CHECK_THROWS_AS(deserialize("", 0), const std::exception&);
    }

    SUBCASE("malformed JSON") {
        const std::string bad = "{not valid json";
        CHECK_THROWS_AS(deserialize(bad.data(), bad.size()), const std::exception&);
    }

    SUBCASE("truncated JSON") {
        Message original;
        original.content = "hello world";
        original.recipient = "bob";

        const std::string encoded = serialize(original);
        CHECK_THROWS_AS(deserialize(encoded.data(), encoded.size() / 2), const std::exception&);
    }

    SUBCASE("missing required field") {
        const std::string missing_recipient = "{\"content\":\"hello\"}";
        CHECK_THROWS_AS(
            deserialize(missing_recipient.data(), missing_recipient.size()),
            const std::exception&);

        const std::string missing_content = "{\"recipient\":\"bob\"}";
        CHECK_THROWS_AS(
            deserialize(missing_content.data(), missing_content.size()),
            const std::exception&);
    }

    SUBCASE("wrong field types") {
        const std::string wrong_type = "{\"content\":123,\"recipient\":\"bob\"}";
        CHECK_THROWS_AS(
            deserialize(wrong_type.data(), wrong_type.size()),
            const std::exception&);
    }
}
