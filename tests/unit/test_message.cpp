#include <doctest/doctest.h>

#include <exception>
#include <string>

#include "message.hpp"

TEST_CASE("Message serialize and deserialize round-trip") {
    SUBCASE("typical message with sender") {
        Message original;
        original.content = "hello";
        original.recipient = "bob";
        original.sender = "alice";

        const std::string encoded = serialize(original);
        const Message decoded = deserialize(encoded.data(), encoded.size());

        CHECK(decoded.content == original.content);
        CHECK(decoded.recipient == original.recipient);
        CHECK(decoded.sender == original.sender);
    }

    SUBCASE("respects explicit buffer size boundary") {
        Message original;
        original.content = "bounded";
        original.recipient = "carol";
        original.sender = "dave";

        const std::string encoded = serialize(original);
        const std::string padded = encoded + "GARBAGE_TRAILING_BYTES{{{";

        const Message decoded = deserialize(padded.data(), encoded.size());
        CHECK(decoded.content == original.content);
        CHECK(decoded.recipient == original.recipient);
        CHECK(decoded.sender == original.sender);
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

    SUBCASE("missing required fields") {
        const std::string missing_recipient = "{\"content\":\"hello\",\"sender\":\"alice\"}";
        CHECK_THROWS_AS(
            deserialize(missing_recipient.data(), missing_recipient.size()),
            const std::exception&);

        const std::string missing_content = "{\"recipient\":\"bob\",\"sender\":\"alice\"}";
        CHECK_THROWS_AS(
            deserialize(missing_content.data(), missing_content.size()),
            const std::exception&);

        const std::string missing_sender = "{\"content\":\"hello\",\"recipient\":\"bob\"}";
        CHECK_THROWS_AS(
            deserialize(missing_sender.data(), missing_sender.size()),
            const std::exception&);
    }
}
