# Memory allocators

[简体中文](memory.zh-CN.md) | **English**

CRPC ships four public allocators under `crpc::memory`. Include
[`crpc/memory.hpp`](../include/crpc/memory.hpp) to get all of them at once.

## Which one to pick

| Need | Use |
|---|---|
| Temporary memory for one frame/request, freed all at once | [`arena`](../include/crpc/memory/arena.hpp) |
| A standard container (with an allocator template parameter) backed by an arena | [`pool_allocator<T>`](../include/crpc/memory/pool_allocator.hpp) |
| A `std::pmr::` container backed by an arena | [`arena_resource`](../include/crpc/memory/arena_resource.hpp) |
| A reusable pool of fixed-size objects with borrow/return and a thread-safe queue | [`object_pool<T>`](../include/crpc/memory/object_pool.hpp) |

`arena` is the storage; the other three are adapters or specialized users of it.

## Arena: bump allocation and bulk reset

An arena carves a large block (default 64 KiB) and hands out aligned slices in
sequence. `allocate()` is a pointer bump; there is no per-object free. Call
`reset()` to rewind every normal block for reuse and release oversized blocks.

```cpp
#include <crpc/memory.hpp>

crpc::memory::arena arena;
void* p = arena.allocate(128, alignof(std::max_align_t));
arena.reset();  // p must not be used from here on
```

The arena exposes `used()`, `capacity()`, `block_count()`,
`live_allocations()` and `total_allocations()` so a caller can prove where the
memory went. It never throws and never calls back into the caller: invalid
arguments, exhaustion and zero-byte requests return `nullptr`.

## pool_allocator: allocator-aware STL containers

`pool_allocator<T>` is a C++17 allocator that draws from an arena, so any
container taking an allocator parameter can avoid the global heap.

```cpp
crpc::memory::arena arena(crpc::memory::arena_options{4096});
crpc::memory::pool_allocator<int> alloc(arena);
std::vector<int, crpc::memory::pool_allocator<int>> v(alloc);
v.push_back(1);
```

`deallocate()` is a no-op; the arena reclaims everything at `reset()`. Copies
and rebinds share the same arena, and two allocators compare equal exactly when
they share it. A default-constructed allocator owns a private arena. The only
throw is `std::bad_alloc` from `allocate()` on failure, as the STL requires.

## arena_resource: std::pmr containers

`arena_resource` is a `std::pmr::memory_resource` over an arena, so the
standard polymorphic containers can use CRPC's bump storage:

```cpp
crpc::memory::arena arena;
crpc::memory::arena_resource resource(arena);
std::pmr::vector<int> v(&resource);
v.push_back(1);
std::pmr::map<int, std::pmr::string> m(&resource);
m[1] = "one";
```

It is header-only, borrows (does not own) the arena, and is non-copyable.
`allocate()` turns an arena `nullptr` (including a zero-byte request) into
`std::bad_alloc`, as `std::pmr::memory_resource` requires. `deallocate()` is a
no-op; `is_equal()` compares the underlying arena pointer, so two resources on
the same arena are equal. In builds without compiler RTTI (`/GR-`, `-fno-rtti`)
cross-instance identity cannot be recovered, so `is_equal()` falls back to
object identity (a resource equals only itself); the arena-borrow and lifetime
rules are unchanged.

## object_pool: fixed-size object reuse

`object_pool<T>` keeps a thread-safe queue of reusable fixed-size objects with
`acquire()` / `return_object()` handles and a `close()` that releases waiters.
It gives each borrow a generation id so a stale handle cannot return a slot
that has since been recycled. Unlike the arena adapters, it constructs and
destroys each object and supports a per-object `free`.

## Lifetime and thread rules

1. **The arena must outlive** every allocator/resource created from it and every
   container using them.
2. **Destroy every container first, then call `arena::reset()`**. After a reset
   all previously handed-out pointers are dangling, even though the memory is
   still mapped.
3. **Arena-based allocators are not thread-safe.** Use one arena per thread or
   per request, or provide external synchronisation. `arena_resource` adds no
   internal lock; `object_pool<T>` is the exception — it is thread-safe by
   design.
4. Shared arenas need external synchronisation even through `pool_allocator`
   or `arena_resource`; copy/rebind only shares the arena, never a lock.

## Statistics

`arena` reports `used`, `capacity`, `block_count`, `live_allocations` and
`total_allocations`; all are single-threaded snapshots. `object_pool<T>` reports
its own in-use/peak counters. Use them in tests to prove that memory is drawn
from the intended source and reclaimed at the expected point.
