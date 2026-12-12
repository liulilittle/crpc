// CRPC -- a full-duplex channel between two processes on one machine.
//
// Everything here is in-process: two `channel` objects over one mapping stand in for
// two processes. What that covers is the whole protocol -- layout, readiness, the
// direction each end binds, and the back-pressure behaviour -- and what it does not
// cover is the operating system's part (two real processes, two views, two address
// spaces). The distinction matters: a bug in the layout or the direction shows up
// here, a bug in the mapping shows up in `test_fs_shared_memory`.
//
// The direction test is the one that earned its place: an earlier version rebuilt the
// views after a move as if every end were the creator, so a joined end silently
// swapped its rings. Both ends still worked, just talking to themselves.
#include <crpc/ipc/channel.hpp>

#include <atomic>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <thread>
#include <vector>

#include "test_framework.hpp"

using namespace crpc;
using namespace crpc::ipc;

namespace {

std::string unique_name(const char* stem) {
    static std::atomic<unsigned> counter{0};
    const unsigned tail = counter.fetch_add(1, std::memory_order_relaxed);
    return std::string("crpc_chan_") + stem + "_" +
           std::to_string(reinterpret_cast<std::uintptr_t>(&counter)) + "_" +
           std::to_string(tail);
}

struct session {
    std::string name = unique_name("s");
    ~session() { (void)fs::shared_memory::remove(name); }
};

std::vector<std::byte> bytes_of(std::string_view text) {
    std::vector<std::byte> out(text.size());
    if (!text.empty()) {
        std::memcpy(out.data(), text.data(), text.size());
    }
    return out;
}

std::string text_of(span<const std::byte> view) {
    return std::string(reinterpret_cast<const char*>(view.data()), view.size());
}

} // namespace

CRPC_TEST(channel_create_and_join_produce_a_working_pair) {
    session s;
    auto creator = channel::create(s.name, 256);
    CRPC_CHECK(creator.ok());
    if (!creator.ok()) {
        return;
    }
    auto joiner = channel::join(s.name);
    CRPC_CHECK(joiner.ok());
    if (!joiner.ok()) {
        return;
    }
    CRPC_CHECK_EQ(static_cast<std::size_t>(256), creator.value().capacity());
    CRPC_CHECK_EQ(static_cast<std::size_t>(256), joiner.value().capacity());

    // Creator -> joiner.
    const std::vector<std::byte> hello = bytes_of("hello");
    CRPC_CHECK(creator.value().try_send(span<const std::byte>(hello.data(), hello.size())));
    CRPC_CHECK_EQ(static_cast<std::size_t>(5), joiner.value().pending());

    std::byte out[64];
    const std::size_t got = joiner.value().try_receive(span<std::byte>(out, sizeof(out)));
    CRPC_CHECK_EQ(static_cast<std::size_t>(5), got);
    CRPC_CHECK_EQ(std::string("hello"), text_of(span<const std::byte>(out, got)));

    // Joiner -> creator: the other ring, in the other direction. A channel that wired
    // both ends to one ring would pass the block above and fail here.
    const std::vector<std::byte> back = bytes_of("reply");
    CRPC_CHECK(joiner.value().try_send(span<const std::byte>(back.data(), back.size())));
    CRPC_CHECK_EQ(static_cast<std::size_t>(5), creator.value().pending());
    const std::size_t got_back = creator.value().try_receive(span<std::byte>(out, sizeof(out)));
    CRPC_CHECK_EQ(static_cast<std::size_t>(5), got_back);
    CRPC_CHECK_EQ(std::string("reply"), text_of(span<const std::byte>(out, got_back)));

    // Each direction is independent: a send one way must not show up as pending on
    // the sender's own receive side.
    CRPC_CHECK_EQ(static_cast<std::size_t>(0), creator.value().pending());
    CRPC_CHECK_EQ(static_cast<std::size_t>(0), joiner.value().pending());
}

CRPC_TEST(channel_survives_a_move_without_swapping_its_ends) {
    session s;
    auto created = channel::create(s.name, 128);
    CRPC_CHECK(created.ok());
    if (!created.ok()) {
        return;
    }
    auto joined = channel::join(s.name);
    CRPC_CHECK(joined.ok());
    if (!joined.ok()) {
        return;
    }

    // Move both ends the way a caller holding them in an optional/container would.
    channel creator = std::move(created.value());
    channel joiner = std::move(joined.value());

    const std::vector<std::byte> payload = bytes_of("after-move");
    CRPC_CHECK(creator.try_send(span<const std::byte>(payload.data(), payload.size())));

    // If the move had rebuilt the joiner as a creator, this would read its own ring
    // (empty) instead of the creator's.
    std::byte out[32];
    const std::size_t got = joiner.try_receive(span<std::byte>(out, sizeof(out)));
    CRPC_CHECK_EQ(static_cast<std::size_t>(10), got);
    CRPC_CHECK_EQ(std::string("after-move"),
                  text_of(span<const std::byte>(out, got)));
}

CRPC_TEST(channel_create_is_exclusive_and_join_requires_a_creator) {
    session s;
    (void)fs::shared_memory::remove(s.name);

    auto missing = channel::join(s.name);
    CRPC_CHECK_FALSE(missing.ok());
    if (!missing.ok()) {
        CRPC_CHECK_EQ(static_cast<int>(rpc_code::not_found),
                      static_cast<int>(missing.error().code));
    }

    auto first = channel::create(s.name, 64);
    CRPC_CHECK(first.ok());
    if (!first.ok()) {
        return;
    }
    // A second creator must be refused: two creators would each believe they own the
    // outbound ring.
    auto second = channel::create(s.name, 64);
    CRPC_CHECK_FALSE(second.ok());
    if (!second.ok()) {
        CRPC_CHECK_EQ(static_cast<int>(rpc_code::failed_precondition),
                      static_cast<int>(second.error().code));
    }
}

CRPC_TEST(channel_rejects_a_zero_capacity_ring) {
    session s;
    auto bad = channel::create(s.name, 0);
    CRPC_CHECK_FALSE(bad.ok());
    if (!bad.ok()) {
        CRPC_CHECK_EQ(static_cast<int>(rpc_code::invalid_argument),
                      static_cast<int>(bad.error().code));
    }
    // A refused creation must not leave a name behind.
    auto exists = fs::shared_memory::exists(s.name);
    CRPC_CHECK(exists.ok());
    if (exists.ok()) {
        CRPC_CHECK_FALSE(exists.value());
    }
}

CRPC_TEST(channel_reports_back_pressure_instead_of_dropping) {
    session s;
    auto creator = channel::create(s.name, 16);
    CRPC_CHECK(creator.ok());
    if (!creator.ok()) {
        return;
    }
    auto joiner = channel::join(s.name);
    CRPC_CHECK(joiner.ok());
    if (!joiner.ok()) {
        return;
    }

    const std::vector<std::byte> sixteen(16, std::byte{'a'});
    CRPC_CHECK(creator.value().try_send(span<const std::byte>(sixteen.data(), sixteen.size())));
    CRPC_CHECK_EQ(static_cast<std::size_t>(0), creator.value().send_capacity());

    // Full: the next send must be refused, not silently truncate or wrap over the
    // unread data.
    const std::byte one{'b'};
    CRPC_CHECK_FALSE(creator.value().try_send(span<const std::byte>(&one, 1)));

    // What was queued is intact.
    std::vector<std::byte> out(16);
    const std::size_t got =
        joiner.value().try_receive(span<std::byte>(out.data(), out.size()));
    CRPC_CHECK_EQ(static_cast<std::size_t>(16), got);
    CRPC_CHECK_EQ(std::string(16, 'a'), text_of(span<const std::byte>(out.data(), got)));

    // Draining restores room.
    CRPC_CHECK_EQ(static_cast<std::size_t>(16), creator.value().send_capacity());
}

CRPC_TEST(channel_carries_a_stream_between_threads_in_order) {
    session s;
    auto created = channel::create(s.name, 512);
    CRPC_CHECK(created.ok());
    if (!created.ok()) {
        return;
    }
    auto joined = channel::join(s.name);
    CRPC_CHECK(joined.ok());
    if (!joined.ok()) {
        return;
    }

    constexpr int kRecords = 300;
    constexpr std::size_t kRecord = 8;
    std::vector<std::uint64_t> received;
    received.reserve(kRecords);
    std::atomic<bool> done{false};

    std::thread consumer([&] {
        std::byte buf[kRecord];
        while (!done.load(std::memory_order_acquire) ||
               static_cast<int>(received.size()) < kRecords) {
            const std::size_t got = joined.value().try_receive(span<std::byte>(buf, kRecord));
            if (got == 0) {
                std::this_thread::yield();
                continue;
            }
            CRPC_CHECK_EQ(kRecord, got);
            std::uint64_t value = 0;
            std::memcpy(&value, buf, sizeof(value));
            received.push_back(value);
            if (static_cast<int>(received.size()) >= kRecords) {
                break;
            }
        }
    });

    for (int i = 0; i < kRecords; ++i) {
        const std::uint64_t value = static_cast<std::uint64_t>(i);
        std::byte record[kRecord] = {};
        std::memcpy(record, &value, sizeof(value));
        // The ring is smaller than the total, so this is genuine back-pressure: the
        // test spins until the consumer drains, which is the behaviour a caller with
        // no retry would see as "full".
        while (!created.value().try_send(span<const std::byte>(record, kRecord))) {
            std::this_thread::yield();
        }
    }
    done.store(true, std::memory_order_release);
    consumer.join();

    CRPC_CHECK_EQ(static_cast<std::size_t>(kRecords), received.size());
    bool in_order = true;
    for (int i = 0; i < kRecords; ++i) {
        if (received[static_cast<std::size_t>(i)] != static_cast<std::uint64_t>(i)) {
            in_order = false;
            break;
        }
    }
    CRPC_CHECK(in_order);
}

// --- I-group defect regression cases -------------------------------------------
// These define the RED evidence for the double-audited C1/C1b/C3/C5/C6/C7 defects.
// Each must FAIL against the unfixed product code and PASS after the minimal fix.

// C1[C1b]: create() must reject a capacity whose mapping size would overflow size_t.
// cap=2^63 makes `channel_fixed_size + 2*cap` wrap to 88 bytes, so the unfixed
// create() maps 88 bytes while claiming 2^63 and then writes ring controls past the
// end -> access violation. The fixed create() rejects it with invalid_argument and
// leaves no name behind. This case never dereferences the result on the fixed path.
CRPC_TEST(channel_create_rejects_overflowing_capacity) {
    session s;
    constexpr std::size_t huge = std::size_t{1} << (sizeof(std::size_t) * 8 - 1);
    auto bad = channel::create(s.name, huge);
    CRPC_CHECK_FALSE(bad.ok());
    if (!bad.ok()) {
        CRPC_CHECK_EQ(static_cast<int>(rpc_code::invalid_argument),
                      static_cast<int>(bad.error().code));
    }
    auto exists = fs::shared_memory::exists(s.name);
    CRPC_CHECK(exists.ok());
    if (exists.ok()) {
        CRPC_CHECK_FALSE(exists.value());
    }
}

// C1b boundary: the largest accepted capacity is (SIZE_MAX - fixed)/2. One past it
// also wraps (to fixed+2) and must be rejected; the exact bound must be accepted
// without overflow. We check the arithmetic and rejection without actually mapping
// the (astronomically large) bound mapping.
CRPC_TEST(channel_create_rejects_capacity_at_overflow_boundary) {
    session s;
    constexpr std::size_t fixed = channel_fixed_size;
    constexpr std::size_t bound = (std::numeric_limits<std::size_t>::max() - fixed) / 2;
    CRPC_CHECK_EQ(fixed, channel_mapping_size(0));
    CRPC_CHECK_EQ(fixed + 2 * bound, channel_mapping_size(bound));
    auto over = channel::create(s.name, bound + 1);
    CRPC_CHECK_FALSE(over.ok());
    if (!over.ok()) {
        CRPC_CHECK_EQ(static_cast<int>(rpc_code::invalid_argument),
                      static_cast<int>(over.error().code));
    }
}

// C1b join half: a malicious/foreign header that claims capacity=2^63 in a tiny
// mapping must be rejected. The unfixed join checks
// `size < channel_mapping_size(capacity)` with a wrapped size (216/88 bytes) and
// accepts the oversized span -> later reads are out of bounds. Fixed join uses
// safe arithmetic and rejects with failed_precondition.
CRPC_TEST(channel_join_rejects_capacity_that_overflows_its_mapping) {
    session s;
    (void)fs::shared_memory::remove(s.name);
    // A minimal valid channel mapping (capacity 64) to get a name on the host.
    auto seed = channel::create(s.name, 64);
    CRPC_REQUIRE(seed.ok());
    // Keep seed alive: on Windows the named mapping exists only while a handle is
    // open. Open a second view and corrupt the header capacity in place.
    auto raw = fs::shared_memory::open(s.name, 0, fs::shared_memory_mode::open_existing);
    CRPC_REQUIRE(raw.ok());
    CRPC_REQUIRE(raw.value().size() >= channel_fixed_size);
    auto* header = reinterpret_cast<channel_header*>(raw.value().bytes().data());
    header->magic = channel_magic;
    header->capacity = std::size_t{1} << (sizeof(std::size_t) * 8 - 1);
    header->ready.store(1, std::memory_order_release);

    auto joined = channel::join(s.name);
    CRPC_CHECK_FALSE(joined.ok());
    if (!joined.ok()) {
        CRPC_CHECK_EQ(static_cast<int>(rpc_code::failed_precondition),
                      static_cast<int>(joined.error().code));
    }
}

// C3: during the creation window BEFORE the creator publishes magic, join must
// report the retryable `unavailable`, not `failed_precondition`. The unfixed code
// checks magic first: a header with magic != channel_magic returns
// failed_precondition even when ready==0 ("still being created"). The fixed code
// checks ready FIRST, so any not-yet-ready header yields unavailable.
CRPC_TEST(channel_join_reports_unavailable_during_ready_window) {
    session s;
    (void)fs::shared_memory::remove(s.name);
    auto seed = channel::create(s.name, 64);
    CRPC_REQUIRE(seed.ok());
    auto raw = fs::shared_memory::open(s.name, 0, fs::shared_memory_mode::open_existing);
    CRPC_REQUIRE(raw.ok());
    auto* header = reinterpret_cast<channel_header*>(raw.value().bytes().data());
    header->magic = 0; // creator has not published magic yet
    header->ready.store(0, std::memory_order_release);

    auto joined = channel::join(s.name);
    CRPC_CHECK_FALSE(joined.ok());
    if (!joined.ok()) {
        CRPC_CHECK_EQ(static_cast<int>(rpc_code::unavailable),
                      static_cast<int>(joined.error().code));
    }
}

// C5: a move must transfer shard_ to the destination and null it in the source.
// With the bug, the destination keeps shard_==nullptr (notify lost) and the source
// retains the pointer (dangling binding). Both are asserted white-box via the
// CRPC_TESTING seam exposed on channel. This is the C5 structural red evidence.
CRPC_TEST(channel_move_transfers_and_clears_runtime_binding) {
    session s;
    auto created = channel::create(s.name, 64);
    CRPC_REQUIRE(created.ok());
    auto joined = channel::join(s.name);
    CRPC_REQUIRE(joined.ok());

    crpc::runtime_options options;
    crpc::runtime shard(options);
    created.value().bind_runtime(&shard);
    CRPC_CHECK(&shard == created.value().test_runtime_binding());

    channel moved = std::move(created.value());
    CRPC_CHECK(&shard == moved.test_runtime_binding());
    CRPC_CHECK(nullptr == created.value().test_runtime_binding());

    // Move-assignment path too.
    channel assigned;
    assigned = std::move(moved);
    CRPC_CHECK(&shard == assigned.test_runtime_binding());
    CRPC_CHECK(nullptr == moved.test_runtime_binding());
}

// C6: ring_control is NOT 64-byte aligned; the comment claiming alignas(64) is
// wrong. Pin the real ABI so a future accidental alignas change is caught.
CRPC_TEST(channel_ring_control_abi_is_documented_actual_alignment) {
    CRPC_CHECK_EQ(static_cast<std::size_t>(8), alignof(ring_control));
    CRPC_CHECK_EQ(static_cast<std::size_t>(32), sizeof(ring_control));
    CRPC_CHECK_EQ(static_cast<std::size_t>(88), channel_fixed_size);
}

// C7: an atomic u64 shared across processes must be lock-free on this platform;
// the product header must carry a static_assert guard. The guard is a compile-time
// property; this case asserts the platform fact it relies on at runtime too.
CRPC_TEST(channel_atomic_u64_is_lock_free) {
    CRPC_CHECK(std::atomic<std::uint64_t>::is_always_lock_free);
    std::atomic<std::uint64_t> value{0};
    value.store(1, std::memory_order_relaxed);
    CRPC_CHECK_EQ(static_cast<std::uint64_t>(1),
                  value.load(std::memory_order_relaxed));
}

CRPC_TEST_MAIN()
