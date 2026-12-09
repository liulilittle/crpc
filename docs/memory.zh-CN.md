# 内存分配器

**简体中文** | [English](memory.md)

`crpc::memory` 提供四个公共分配器。include [`crpc/memory.hpp`](../include/crpc/memory.hpp) 即可一次获得全部。

## 如何选择

| 需求 | 使用 |
|---|---|
| 一帧/一个请求的临时内存，一次性释放 | [`arena`](../include/crpc/memory/arena.hpp) |
| 带 allocator 模板参数的标准容器，后端为 arena | [`pool_allocator<T>`](../include/crpc/memory/pool_allocator.hpp) |
| `std::pmr::` 容器，后端为 arena | [`arena_resource`](../include/crpc/memory/arena_resource.hpp) |
| 可复用的固定大小对象池，带借出/归还与线程安全队列 | [`object_pool<T>`](../include/crpc/memory/object_pool.hpp) |

`arena` 是存储本身；其余三个是它的适配器或专用使用者。

## arena：bump 分配与批量 reset

arena 切出一大块（默认 64 KiB），按序切出对齐的片段。`allocate()` 只移动指针；没有单对象释放。调用 `reset()` 回退所有普通块供复用，并释放超大块。

```cpp
#include <crpc/memory.hpp>

crpc::memory::arena arena;
void* p = arena.allocate(128, alignof(std::max_align_t));
arena.reset();  // 从此处起 p 不可再使用
```

arena 暴露 `used()` / `capacity()` / `block_count()` / `live_allocations()` / `total_allocations()`，让调用方确认内存去向。它从不抛异常、不回调调用方：非法参数、耗尽与零字节请求都返回 `nullptr`。

## pool_allocator：带分配器参数的 STL 容器

`pool_allocator<T>` 是从 arena 取内存的 C++17 分配器，使任何带 allocator 参数的容器避开全局堆。

```cpp
crpc::memory::arena arena(crpc::memory::arena_options{4096});
crpc::memory::pool_allocator<int> alloc(arena);
std::vector<int, crpc::memory::pool_allocator<int>> v(alloc);
v.push_back(1);
```

`deallocate()` 是空操作；arena 在 `reset()` 时统一回收。拷贝与 rebind 共享同一 arena；两个分配器仅在共享 arena 时相等。默认构造的分配器拥有私有 arena。`allocate()` 失败时按 STL 要求抛且仅抛 `std::bad_alloc`。

## arena_resource：std::pmr 容器

`arena_resource` 是建立在 arena 上的 `std::pmr::memory_resource`，让标准多态容器使用 CRPC 的 bump 存储：

```cpp
crpc::memory::arena arena;
crpc::memory::arena_resource resource(arena);
std::pmr::vector<int> v(&resource);
v.push_back(1);
std::pmr::map<int, std::pmr::string> m(&resource);
m[1] = "one";
```

它是 header-only，借用（不拥有）arena，不可拷贝。`allocate()` 把 arena 的 `nullptr`（含零字节请求）转换为 `std::bad_alloc`，符合 `std::pmr::memory_resource` 契约。`deallocate()` 为空操作；`is_equal()` 比较底层 arena 指针，因此同一 arena 上的两个 resource 相等；在无编译器 RTTI 的构建（`/GR-`、`-fno-rtti`）中无法恢复跨实例类型，`is_equal()` 退化为对象身份比较（resource 只等于自身），借用与生命周期规则不变。

## object_pool：固定大小对象复用

`object_pool<T>` 维护一个线程安全的复用对象队列，提供 `acquire()` / `return_object()` 句柄与释放等待者的 `close()`。每次借出带 generation id，陈旧句柄无法归还已被回收的槽位。与 arena 适配器不同，它逐一构造/析构对象，并支持单对象 `free`。

## 生命周期与线程规则

1. **arena 必须比**由它创建的分配器/resource 以及使用它们的容器**活得更久**。
2. **先销毁所有容器，再调用 `arena::reset()`**。reset 后所有已发出的指针都是悬垂的，即使内存仍映射。
3. **基于 arena 的分配器不是线程安全的。** 每线程/每请求各用一个 arena，或提供外部同步。`arena_resource` 不引入内部锁；`object_pool<T>` 是例外——它本身线程安全。
4. 共享 arena 即使通过 `pool_allocator` 或 `arena_resource` 也需要外部同步；拷贝/rebind 只共享 arena，不共享锁。

## 统计

`arena` 提供 `used` / `capacity` / `block_count` / `live_allocations` / `total_allocations`，均为单线程快照。`object_pool<T>` 提供自己的 in-use/peak 计数。在测试中用它们证明内存来自预期位置、在预期时刻被回收。
