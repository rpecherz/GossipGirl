#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "client_registry.hpp"
#include "client_session.hpp"

namespace {

class RegistrationGuard {
public:
    RegistrationGuard(std::string address, std::shared_ptr<ClientSession> session)
        : address_(std::move(address)), session_(std::move(session)), registered_(false) {}

    ~RegistrationGuard() {
        unregister();
    }

    RegistrationGuard(const RegistrationGuard&) = delete;
    RegistrationGuard& operator=(const RegistrationGuard&) = delete;

    bool registerNow() {
        registered_ = registerClient(address_, session_);
        return registered_;
    }

    void unregister() {
        if (registered_) {
            unregisterClient(address_, session_);
            registered_ = false;
        }
    }

private:
    std::string address_;
    std::shared_ptr<ClientSession> session_;
    bool registered_;
};

} // namespace

TEST_CASE("client_registry registration, duplicate rejection, and re-registration") {
    auto s1 = std::make_shared<ClientSession>();
    auto s2 = std::make_shared<ClientSession>();

    CHECK_FALSE(registerClient("", s1));

    RegistrationGuard guard1("reg_dup_alice", s1);
    REQUIRE(guard1.registerNow());

    CHECK_FALSE(registerClient("reg_dup_alice", s2));

    guard1.unregister();
    {
        std::lock_guard<std::mutex> lock(s1->mutex);
        CHECK_FALSE(s1->active);
    }

    RegistrationGuard guard2("reg_dup_alice", s2);
    CHECK(guard2.registerNow());
}

TEST_CASE("client_registry delivers messages to online client") {
    auto session = std::make_shared<ClientSession>();
    RegistrationGuard guard("reg_online_bob", session);
    REQUIRE(guard.registerNow());

    Message msg;
    msg.sender = "alice";
    msg.recipient = "reg_online_bob";
    msg.content = "hello online";

    moveMessageToInbox(msg);

    std::unique_lock<std::mutex> lock(session->mutex);
    REQUIRE(session->inbox.size() == 1);
    CHECK(session->inbox.front().sender == "alice");
    CHECK(session->inbox.front().content == "hello online");
}

TEST_CASE("client_registry buffers pending messages for offline recipient in FIFO order") {
    const std::string recipient = "reg_offline_carol";

    for (int i = 1; i <= 3; ++i) {
        Message msg;
        msg.sender = "alice";
        msg.recipient = recipient;
        msg.content = "pending-" + std::to_string(i);
        moveMessageToInbox(msg);
    }

    auto session = std::make_shared<ClientSession>();
    RegistrationGuard guard(recipient, session);
    REQUIRE(guard.registerNow());

    {
        std::lock_guard<std::mutex> lock(session->mutex);
        REQUIRE(session->inbox.size() == 3);
        for (int i = 1; i <= 3; ++i) {
            CHECK(session->inbox.front().content == "pending-" + std::to_string(i));
            session->inbox.pop();
        }
    }

    // Re-registering later must not replay already delivered pending messages
    guard.unregister();
    auto session2 = std::make_shared<ClientSession>();
    RegistrationGuard guard2(recipient, session2);
    REQUIRE(guard2.registerNow());

    std::lock_guard<std::mutex> lock(session2->mutex);
    CHECK(session2->inbox.empty());
}

TEST_CASE("client_registry handles concurrent producers and consumer safely") {
    const std::string recipient = "reg_concurrent_dave";
    auto session = std::make_shared<ClientSession>();
    RegistrationGuard guard(recipient, session);
    REQUIRE(guard.registerNow());

    const int num_producers = 4;
    const int msgs_per_producer = 25;
    const int total_messages = num_producers * msgs_per_producer;

    int received_count = 0;
    std::thread consumer([&]() {
        while (received_count < total_messages) {
            std::unique_lock<std::mutex> lock(session->mutex);
            session->condition.wait(lock, [&]() {
                return !session->inbox.empty() || !session->active;
            });
            if (!session->active && session->inbox.empty()) {
                break;
            }
            while (!session->inbox.empty()) {
                session->inbox.pop();
                ++received_count;
            }
        }
    });

    std::vector<std::thread> producers;
    producers.reserve(num_producers);
    for (int p = 0; p < num_producers; ++p) {
        producers.emplace_back([&, p]() {
            for (int i = 0; i < msgs_per_producer; ++i) {
                Message msg;
                msg.sender = "producer-" + std::to_string(p);
                msg.recipient = recipient;
                msg.content = "msg-" + std::to_string(i);
                moveMessageToInbox(msg);
            }
        });
    }

    for (auto& t : producers) {
        t.join();
    }
    consumer.join();

    CHECK(received_count == total_messages);
}
