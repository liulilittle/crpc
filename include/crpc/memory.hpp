// CRPC -- unified memory facade.
//
// Include this one header to get every public allocator in crpc::memory:
//   * arena / arena_options          -- bump allocator, bulk reset
//   * arena_resource                 -- std::pmr adapter over the arena
//   * pool_allocator<T>              -- STL-allocator adapter over the arena
//   * object_pool<T>                 -- thread-safe fixed-size object pool
//
// This facade only aggregates; it defines no new types. See docs/memory.md for
// which one to pick and for the lifetime rules (reset only after every user of
// an arena-backed allocator has been destroyed).
#ifndef CRPC_MEMORY_HPP
#define CRPC_MEMORY_HPP

#include <crpc/memory/arena.hpp>
#include <crpc/memory/arena_resource.hpp>
#include <crpc/memory/object_pool.hpp>
#include <crpc/memory/pool_allocator.hpp>

#endif // CRPC_MEMORY_HPP
