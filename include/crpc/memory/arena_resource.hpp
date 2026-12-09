// CRPC -- std::pmr adapter for the arena allocator.
//
// `arena_resource` is a std::pmr::memory_resource backed by crpc::memory::arena.
// It lets standard polymorphic containers (std::pmr::vector/map/string/...)
// draw their storage from a bump arena instead of the global heap:
//
//   crpc::memory::arena arena;
//   crpc::memory::arena_resource resource(arena);
//   std::pmr::vector<int> v(&resource);
//
// Allocation follows the arena exactly: allocate() bumps bytes out of the
// backing arena; deallocate() is a no-op because the arena has no per-object
// free. Everything is reclaimed together by arena::reset(). Therefore every
// container using the resource MUST be destroyed before the arena is reset or
// destroyed, otherwise they keep pointers into storage that is about to be
// reused. Conversely, the resource borrows the arena and does not own it: the
// arena must outlive the resource and all containers using it.
//
// The arena is NOT thread-safe, and neither is this resource: use one per
// thread/request, or provide external synchronisation. There is no internal
// lock -- zero overhead is the point.
//
// Exception boundary: std::pmr::memory_resource requires allocate() to signal
// failure with std::bad_alloc. The arena never throws (it returns nullptr on
// invalid arguments, exhaustion, or a zero-byte request); this adapter turns
// that nullptr into std::bad_alloc, exactly as pool_allocator does.
#ifndef CRPC_MEMORY_ARENA_RESOURCE_HPP
#define CRPC_MEMORY_ARENA_RESOURCE_HPP

#include <cstddef>
#include <memory_resource>
#include <new>

#include <crpc/config.hpp>
#include <crpc/memory/arena.hpp>

namespace crpc {
namespace memory {

class arena_resource final : public std::pmr::memory_resource {
public:
    explicit arena_resource(arena& from) noexcept : arena_(&from) {}

    arena_resource(const arena_resource&) = delete;
    arena_resource& operator=(const arena_resource&) = delete;

    [[nodiscard]] arena* underlying() const noexcept { return arena_; }

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        void* p = arena_->allocate(bytes, alignment);
        if (p == nullptr) {
            throw std::bad_alloc();
        }
        return p;
    }

    void do_deallocate(void*, std::size_t, std::size_t) noexcept override {}

    bool do_is_equal(
        const std::pmr::memory_resource& other) const noexcept override {
#if (defined(_MSC_VER) && defined(_CPPRTTI)) || defined(__cpp_rtti)
        const auto* rhs = dynamic_cast<const arena_resource*>(&other);
        return rhs != nullptr && rhs->arena_ == arena_;
#else
        // Without compiler RTTI we cannot ask `other` whether it is an
        // arena_resource. Fall back to identity: a resource is equal only to
        // itself. Cross-instance equality on a shared arena is available in
        // RTTI-enabled builds (the documented default).
        return this == &other;
#endif
    }

    arena* arena_;
};

} // namespace memory
} // namespace crpc

#endif // CRPC_MEMORY_ARENA_RESOURCE_HPP
