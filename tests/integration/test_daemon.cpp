#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "client.hpp"

extern char** environ;

namespace {

unsigned short pickFreeLoopbackPort() {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(fd >= 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(0);
    REQUIRE(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) == 1);
    REQUIRE(::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);

    sockaddr_in bound{};
    socklen_t len = sizeof(bound);
    REQUIRE(::getsockname(fd, reinterpret_cast<sockaddr*>(&bound), &len) == 0);
    ::close(fd);
    return ntohs(bound.sin_port);
}

class DaemonProcess {
public:
    explicit DaemonProcess(unsigned short port) : port_(port), pid_(-1) {
        const char* env_bin_dir = std::getenv("BIN_DIR");
        const std::string bin_dir = (env_bin_dir != nullptr && env_bin_dir[0] != '\0')
                                        ? std::string(env_bin_dir)
                                        : std::string("build/bin");
        const std::string daemon_bin = bin_dir + "/daemon";

        char log_template[] = "/tmp/gossipgirl_daemon_test_XXXXXX";
        int log_fd = ::mkstemp(log_template);
        REQUIRE(log_fd >= 0);
        log_path_ = log_template;

        posix_spawn_file_actions_t actions;
        REQUIRE(::posix_spawn_file_actions_init(&actions) == 0);
        REQUIRE(::posix_spawn_file_actions_adddup2(&actions, log_fd, STDOUT_FILENO) == 0);
        REQUIRE(::posix_spawn_file_actions_adddup2(&actions, log_fd, STDERR_FILENO) == 0);

        std::vector<std::string> args = {
            daemon_bin, "-i", "127.0.0.1", "-p", std::to_string(port_)};
        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (auto& a : args) {
            argv.push_back(&a[0]);
        }
        argv.push_back(nullptr);

        const int rc = ::posix_spawn(
            &pid_, daemon_bin.c_str(), &actions, nullptr, argv.data(), environ);
        ::posix_spawn_file_actions_destroy(&actions);
        ::close(log_fd);

        REQUIRE(rc == 0);
        REQUIRE(pid_ > 0);
    }

    ~DaemonProcess() {
        stop();
        if (!log_path_.empty()) {
            std::remove(log_path_.c_str());
        }
    }

    DaemonProcess(const DaemonProcess&) = delete;
    DaemonProcess& operator=(const DaemonProcess&) = delete;

    bool waitUntilReady() {
        for (int attempt = 0; attempt < 40; ++attempt) {
            if (!isAlive()) {
                return false;
            }
            Client probe("127.0.0.1", port_);
            if (probe.connect("startup_probe")) {
                probe.disconnect();
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        return false;
    }

    bool isAlive() {
        if (pid_ <= 0) {
            return false;
        }
        int status = 0;
        const pid_t result = ::waitpid(pid_, &status, WNOHANG);
        if (result == 0) {
            return true;
        }
        pid_ = -1;
        return false;
    }

    std::string readLog() const {
        std::ifstream file(log_path_);
        std::ostringstream oss;
        oss << file.rdbuf();
        return oss.str();
    }

    void stop() {
        if (pid_ > 0) {
            ::kill(pid_, SIGTERM);
            int status = 0;
            ::waitpid(pid_, &status, 0);
            pid_ = -1;
        }
    }

private:
    unsigned short port_;
    pid_t pid_;
    std::string log_path_;
};

} // namespace

TEST_CASE("Daemon end-to-end delivery, offline queue, and concurrency") {
    const unsigned short port = pickFreeLoopbackPort();
    DaemonProcess daemon(port);

    const bool ready = daemon.waitUntilReady();
    INFO("Daemon log:\n" << daemon.readLog());
    REQUIRE(ready);

    {
        Client alice("127.0.0.1", port);
        Client bob("127.0.0.1", port);
        REQUIRE(alice.connect("alice"));
        REQUIRE(bob.connect("bob"));

        for (int i = 1; i <= 3; ++i) {
            Message out;
            out.recipient = "bob";
            out.content = "hello-" + std::to_string(i);
            REQUIRE(alice.send(out));
        }

        for (int i = 1; i <= 3; ++i) {
            Message in;
            REQUIRE(bob.receive(in, 2000) == ReceiveResult::Success);
            CHECK(in.sender == "alice");
            CHECK(in.recipient == "bob");
            CHECK(in.content == "hello-" + std::to_string(i));
        }

        Message reply;
        reply.recipient = "alice";
        reply.content = "pong-from-bob";
        REQUIRE(bob.send(reply));

        Message alice_in;
        REQUIRE(alice.receive(alice_in, 2000) == ReceiveResult::Success);
        CHECK(alice_in.sender == "bob");
        CHECK(alice_in.content == "pong-from-bob");
    }

    {
        Client sender("127.0.0.1", port);
        REQUIRE(sender.connect("offline_sender"));

        for (int i = 1; i <= 3; ++i) {
            Message out;
            out.recipient = "offline_receiver";
            out.content = "queued-" + std::to_string(i);
            REQUIRE(sender.send(out));
        }

        // Self-fence: receiving our own message guarantees the 3 prior sends are queued
        Message fence;
        fence.recipient = "offline_sender";
        fence.content = "fence";
        REQUIRE(sender.send(fence));
        Message fence_reply;
        REQUIRE(sender.receive(fence_reply, 2000) == ReceiveResult::Success);
        CHECK(fence_reply.content == "fence");

        Client receiver("127.0.0.1", port);
        REQUIRE(receiver.connect("offline_receiver"));
        for (int i = 1; i <= 3; ++i) {
            Message in;
            REQUIRE(receiver.receive(in, 2000) == ReceiveResult::Success);
            CHECK(in.sender == "offline_sender");
            CHECK(in.content == "queued-" + std::to_string(i));
        }
    }

    {
        const int num_pairs = 4;
        const int msgs_per_pair = 8;

        std::vector<int> sender_ok(num_pairs, 0);
        std::vector<int> receiver_ok(num_pairs, 0);
        std::vector<std::thread> threads;
        threads.reserve(num_pairs * 2);

        for (int p = 0; p < num_pairs; ++p) {
            threads.emplace_back([&, p]() {
                Client rx("127.0.0.1", port);
                if (!rx.connect("conc_rx_" + std::to_string(p))) {
                    return;
                }

                for (int m = 0; m < msgs_per_pair; ++m) {
                    Message in;
                    if (rx.receive(in, 5000) != ReceiveResult::Success) {
                        return;
                    }
                    if (in.sender != "conc_tx_" + std::to_string(p) ||
                        in.content != "payload-" + std::to_string(m)) {
                        return;
                    }
                }
                receiver_ok[p] = 1;
            });

            threads.emplace_back([&, p]() {
                Client tx("127.0.0.1", port);
                if (!tx.connect("conc_tx_" + std::to_string(p))) {
                    return;
                }

                for (int m = 0; m < msgs_per_pair; ++m) {
                    Message out;
                    out.recipient = "conc_rx_" + std::to_string(p);
                    out.content = "payload-" + std::to_string(m);
                    if (!tx.send(out)) {
                        return;
                    }
                }
                sender_ok[p] = 1;
            });
        }

        for (auto& t : threads) {
            t.join();
        }

        for (int p = 0; p < num_pairs; ++p) {
            CHECK(sender_ok[p] == 1);
            CHECK(receiver_ok[p] == 1);
        }
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    const std::string log = daemon.readLog();
    INFO("Daemon log:\n" << log);
    CHECK(daemon.isAlive());
    CHECK(log.find("Sanitizer:") == std::string::npos);
    CHECK(log.find("runtime error:") == std::string::npos);
}
