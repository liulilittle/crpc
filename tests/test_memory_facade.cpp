// CRPC -- the unified memory facade must expose all four allocators.
// This file deliberately includes ONLY the facade header: if the facade misses
// a component or drags in a private header, this translation unit fails to build.
#include <crpc/memory.hpp>

#include <vector>

#include "test_framework.hpp"

CRPC_TEST(facade_header_exposes_all_memory_types) {
    crpc::memory::arena src(crpc::memory::arena_options{4096});
    crpc::memory::arena_resource res(src);
    crpc::memory::pool_allocator<int> alloc(src);
    std::vector<int, crpc::memory::pool_allocator<int>> v(alloc);
    v.push_back(7);

    CRPC_CHECK_EQ(7, v[0]);
    CRPC_CHECK(res.underlying() == &src);
    CRPC_CHECK(src.used() > 0);
}

CRPC_TEST_MAIN()
