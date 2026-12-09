// CRPC -- tests for the std::pmr adapter over the arena allocator.
#include <crpc/memory/arena_resource.hpp>

#include <cstdint>
#include <limits>
#include <map>
#include <memory_resource>
#include <new>
#include <string>
#include <vector>

#include "test_framework.hpp"

using namespace crpc;
using namespace crpc::memory;

CRPC_TEST(ar_pmr_vector_draws_from_arena) {
    arena src(arena_options{4096});
    arena_resource res(src);
    const std::uint64_t before = src.total_allocations();

    std::pmr::vector<int> v(&res);
    for (int i = 0; i < 1000; ++i) {
        v.push_back(i);
    }
    CRPC_CHECK_EQ(std::size_t{1000}, v.size());
    CRPC_CHECK(v[0] == 0 && v[999] == 999);
    CRPC_CHECK(src.total_allocations() > before);
    CRPC_CHECK(src.used() > 0);
}

CRPC_TEST(ar_pmr_map_and_string_work) {
    arena src(arena_options{4096});
    arena_resource res(src);

    std::pmr::map<int, std::pmr::string> m(&res);
    m[1] = "one";
    m[2] = "two";
    CRPC_CHECK_EQ(std::size_t{2}, m.size());
    CRPC_CHECK(m[1] == "one" && m[2] == "two");
    CRPC_CHECK(src.live_allocations() > 0);
}

CRPC_TEST(ar_exhaustion_throws_bad_alloc) {
    arena src(arena_options{4096});
    arena_resource res(src);

    bool threw = false;
    try {
        (void)res.allocate(std::numeric_limits<std::size_t>::max() / 2,
                           alignof(std::max_align_t));
    } catch (const std::bad_alloc&) {
        threw = true;
    }
    CRPC_CHECK(threw);
}

CRPC_TEST(ar_zero_allocation_throws_bad_alloc) {
    arena src(arena_options{4096});
    arena_resource res(src);

    bool threw = false;
    try {
        (void)res.allocate(0, alignof(std::max_align_t));
    } catch (const std::bad_alloc&) {
        threw = true;
    }
    CRPC_CHECK(threw);
}

CRPC_TEST(ar_equality_and_deallocate_noop) {
    arena a(arena_options{4096});
    arena b(arena_options{4096});
    arena_resource r1(a);
    arena_resource r2(a);
    arena_resource r3(b);
    CRPC_CHECK(r1.is_equal(r2));
    CRPC_CHECK(!r1.is_equal(r3));

    void* p = r1.allocate(64, alignof(std::max_align_t));
    CRPC_CHECK(p != nullptr);
    const std::size_t used_before = a.used();
    r1.deallocate(p, 64, alignof(std::max_align_t));
    CRPC_CHECK_EQ(used_before, a.used()); // no-op: reclaimed only at reset()
    a.reset();
    CRPC_CHECK_EQ(std::size_t{0}, a.used());
}

CRPC_TEST(ar_alignment_is_honoured) {
    arena src(arena_options{4096});
    arena_resource res(src);
    for (std::size_t align = 1; align <= 64; align *= 2) {
        void* p = res.allocate(7, align);
        CRPC_CHECK(p != nullptr);
        CRPC_CHECK_EQ(std::uintptr_t{0},
                      reinterpret_cast<std::uintptr_t>(p) % align);
    }
}

CRPC_TEST_MAIN()
