#!/usr/bin/env bash
set -euo pipefail

BIN_DIR="${BIN_DIR:-build/bin}"
DAEMON_BIN="${BIN_DIR}/daemon"
CLIENT_BIN="${BIN_DIR}/test_client"

if [ ! -x "$DAEMON_BIN" ] || [ ! -x "$CLIENT_BIN" ]; then
    echo "ERROR: Expected executables '$DAEMON_BIN' and '$CLIENT_BIN'" >&2
    exit 1
fi

TMP_DIR="$(mktemp -d)"
DAEMON_LOG="${TMP_DIR}/daemon.log"
DAEMON_PID=""

cleanup() {
    local status=$?
    if [ -n "$DAEMON_PID" ] && kill -0 "$DAEMON_PID" 2>/dev/null; then
        kill "$DAEMON_PID" 2>/dev/null || true
        wait "$DAEMON_PID" 2>/dev/null || true
    fi
    if [ "$status" -ne 0 ] && [ -f "$DAEMON_LOG" ]; then
        echo "--- Daemon log ---" >&2
        cat "$DAEMON_LOG" >&2
    fi
    rm -rf "$TMP_DIR"
}
trap cleanup EXIT

"$DAEMON_BIN" >"$DAEMON_LOG" 2>&1 &
DAEMON_PID=$!

# Wait for daemon startup and verify single-client echo
READY=0
OUTPUT=""
for _ in $(seq 1 30); do
    if ! kill -0 "$DAEMON_PID" 2>/dev/null; then
        echo "ERROR: Daemon exited prematurely during startup" >&2
        exit 1
    fi
    if OUTPUT="$("$CLIENT_BIN" 2>/dev/null)"; then
        READY=1
        break
    fi
    sleep 0.1
done

if [ "$READY" -ne 1 ]; then
    echo "ERROR: Timed out waiting for daemon on port 8080" >&2
    exit 1
fi

if [ "$OUTPUT" != "bob: hello" ]; then
    echo "ERROR: Expected 'bob: hello', got '$OUTPUT'" >&2
    exit 1
fi

# Run concurrent clients in waves to exercise daemon multithreading (especially under TSan)
for wave in 1 2; do
    PIDS=()
    for i in $(seq 1 8); do
        "$CLIENT_BIN" >"${TMP_DIR}/client_${wave}_${i}.out" 2>"${TMP_DIR}/client_${wave}_${i}.err" &
        PIDS+=($!)
    done

    for idx in "${!PIDS[@]}"; do
        if ! wait "${PIDS[$idx]}"; then
            i=$((idx + 1))
            echo "ERROR: Concurrent client (wave $wave, #$i) failed:" >&2
            cat "${TMP_DIR}/client_${wave}_${i}.err" >&2
            exit 1
        fi
    done

    for i in $(seq 1 8); do
        GOT="$(cat "${TMP_DIR}/client_${wave}_${i}.out")"
        if [ "$GOT" != "bob: hello" ]; then
            echo "ERROR: Wave $wave client #$i expected 'bob: hello', got '$GOT'" >&2
            exit 1
        fi
    done
done

# Give detached worker threads a moment to finish cleanup, then verify daemon health
sleep 0.2
if ! kill -0 "$DAEMON_PID" 2>/dev/null; then
    echo "ERROR: Daemon crashed during integration test" >&2
    exit 1
fi

if grep -E "Sanitizer:|runtime error:" "$DAEMON_LOG" >/dev/null 2>&1; then
    echo "ERROR: Sanitizer error detected in daemon output" >&2
    exit 1
fi

echo "Integration test passed (1 single + 16 concurrent clients)"
