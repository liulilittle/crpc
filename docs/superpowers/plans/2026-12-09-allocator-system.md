# Allocator System Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 让 CRPC 已有的 memory 三件套成为成体系、可被标准库生态使用、有统一入口与文档的 API 基础设施：新增 header-only 的 `crpc::memory::arena_resource`（std::pmr::memory_resource 子类）+ 门面头 `crpc/memory.hpp` + 中英文档与强制索引。

**Architecture:** 复用现有 `crpc::memory::arena`（bump 分配、reset 批量回收）作为后端；`arena_resource` 用内置虚表把 pmr 容器的 allocate/deallocate/is_equal 转发给 arena；不新增 .cpp、不加 CRPC_API、不改任何既有 ABI；文档与索引按 docs_lint 强制规则同步。

**Tech Stack:** C++17、`<memory_resource>`（header-only）、项目测试框架 `tests/test_framework.hpp`（CRPC_TEST/CRPC_CHECK）、CMake glob 自动注册测试、docs_lint 门禁。

**Spec:** `docs/superpowers/specs/2026-12-09-allocator-system-design.md`

## Global Constraints

- C++17 为下限（`CMakeLists.txt:59-63` `CMAKE_CXX_STANDARD 17` / `CXX_STANDARD_REQUIRED ON` / `EXTENSIONS OFF`）；`<memory_resource>` 的 `std::pmr::memory_resource` 是 header-only，无需额外链接。
- `arena_resource` 非线程安全：沿用 arena 语义，每线程/每请求独占，跨线程需外部同步；不内部加锁。
- `arena_resource` 不拥有 arena：构造借用 `arena&`，用户保证 arena 存活；先销毁所有使用该 resource 的 pmr 容器，再 `arena::reset()`。
- 不改既有 `arena`/`pool_allocator`/`object_pool` 的语义或 ABI；不新增 .cpp；不加 CRPC_API（header-only 内联虚析构）。
- 命名：`crpc::memory::arena_resource`，新头 `include/crpc/memory/arena_resource.hpp`，门面头 `include/crpc/memory.hpp`。
- TDD：先写失败测试→确认失败→最小实现→通过；变异红绿；C0 零错零警告（MSVC /W4 /WX + GCC/clang -Werror）。
- 文档强制项：新增 `docs/memory.md`/`docs/memory.zh-CN.md` 必须被 `docs/README.md`/`README.zh-CN.md` 链接；两个新公开头路径必须以 `include/crpc/memory.hpp` 与 `include/crpc/memory/arena_resource.hpp` 字面出现在 `docs/api/README.md` 与 `docs/api/README.zh-CN.md`（docs_lint `docs_api_index_lists_every_public_header` 与 `docs_index_links_every_document` 硬门）。
- 工作产物仅在 `F:\crpc` 内；临时文件 `.opencode/tmp/`；禁止 C 盘、禁止裸 exe（SEH + Start-Process/WaitForExit）、禁止 checkout/reset/restore/merge、禁止重启宿主机。

## Review Focus

- **arena 生命周期短于 pmr 容器**：resource 借用的 arena 被 reset/销毁后容器仍析构 → 悬垂。测试 pin：构造 arena、pmr 容器、先销毁容器再 reset 的正常路径；文档显式写明顺序约束。
- **arena 耗尽**：`arena::allocate` 返回 nullptr → `do_allocate` 必须抛 `std::bad_alloc`（memory_resource 契约），不能返回 nullptr。测试 pin：容量极小的 arena + 大量 pmr 分配触发 bad_alloc。
- **0 字节分配**：`arena::allocate(0)` 返回 nullptr → `do_allocate(0,...)` 必须抛 bad_alloc（与 pool_allocator::allocate(0) 返回 nullptr 的差异，文档写明）。测试 pin。
- **对齐契约**：pmr 传入非 2 次幂对齐（非法输入）与合法对齐的行为；arena 要求 alignment 为 2 的幂。测试 pin：合法 alignof(max_align_t) 分配地址对齐；非法对齐返回 nullptr→bad_alloc。
- **is_equal 语义**：两个 resource 包裹同一 arena 必须相等、不同 arena 不等（让 pmr 容器 move/swap 优化正确）。测试 pin。
- **docs_lint 强制索引**：新文档/新头遗漏索引 → CI 红。测试 pin：跑 `crpc_test_docs_lint` 全绿。

---

### Task 1: `arena_resource` header-only 类 + TDD

**Files:**
- Create: `include/crpc/memory/arena_resource.hpp`
- Test: `tests/test_memory_pmr.cpp`

**Interfaces:**
- Consumes: `crpc::memory::arena`（`arena::allocate(bytes, alignment) -> void*`、`arena` 不可复制）
- Produces: `crpc::memory::arena_resource`（`explicit arena_resource(arena&) noexcept`；继承 `std::pmr::memory_resource`；`do_allocate/do_deallocate/do_is_equal` 覆盖；拷贝构造/赋值 delete）

- [ ] **Step 1: 写失败测试** `tests/test_memory_pmr.cpp`，包含 5 个用例：
  - `ar_pmr_vector_draws_from_arena`：`arena src(arena_options{4096})`；`std::pmr::vector<int> v(&resource)` 插入 1000 元素；断言 `src.total_allocations() > 0`、元素值正确、`src.used() > 0`。
  - `ar_pmr_map_and_string_work`：`std::pmr::map<int,std::pmr::string>` 插入/查找；断言值正确、`src.live_allocations() > 0`。
  - `ar_exhaustion_throws_bad_alloc`：极小 arena（如 block_bytes=64）+ pmr 容器分配超大元素；断言抛出 `std::bad_alloc`。
  - `ar_zero_and_equal`：两个 resource 的同 arena 判等、不同 arena 判不等；`allocate(0)` 抛 bad_alloc。
  - `ar_alignment`：分配返回地址按 `alignof(std::max_align_t)` 对齐（`reinterpret_cast<std::uintptr_t>(p) % align == 0`）。
  - 文件首行 include `<crpc/memory/arena_resource.hpp>`、`test_framework.hpp`；末尾 `CRPC_TEST_MAIN`（参照 tests/test_memory_pool_allocator.cpp:1-30）。
- [ ] **Step 2: 确认失败**：`cmake --build .build-final-audit\build\x64-Release --target crpc_memory_pmr` → 编译失败（头不存在）。
- [ ] **Step 3: 实现** `include/crpc/memory/arena_resource.hpp`（header-only）：
  - include `<crpc/config.hpp>`、`<crpc/memory/arena.hpp>`、`<memory_resource>`、`<new>`。
  - `class arena_resource final : public std::pmr::memory_resource`，`explicit arena_resource(arena& a) noexcept : arena_(&a) {}`，delete 拷贝/赋值。
  - `void* do_allocate(std::size_t bytes, std::size_t alignment) override`：调 `arena_->allocate(bytes, alignment)`；nullptr（含 0 字节）抛 `std::bad_alloc`。
  - `void do_deallocate(void*, std::size_t, std::size_t) override {}`（no-op，注释说明靠 reset 回收）。
  - `bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override`：dynamic_cast 到 `arena_resource*`，按 `arena_` 指针相等。
- [ ] **Step 4: 通过**：构建 + `ctest --test-dir .build-final-audit\build\x64-Release -R memory_pmr --output-on-failure` → 5 case 0 failure。
- [ ] **Step 5: 变异红绿**：
  - 变异 M1：删 `do_allocate` 的 nullptr→throw（改 return nullptr）→ 耗尽/0 字节用例 FAIL；恢复绿。
  - 变异 M2：`do_is_equal` 恒 return true → 不等用例 FAIL；恢复绿。
  - 变异 M3：`do_deallocate` 内调 `arena_->reset()` → 正常用例 FAIL（容器析构后数据错）；恢复绿。
- [ ] **Step 6: Commit**：`git add include/crpc/memory/arena_resource.hpp tests/test_memory_pmr.cpp` → `git commit -m "feat(memory): add arena_resource pmr adapter with tests"`。

### Task 2: 统一门面头 `crpc/memory.hpp`

**Files:**
- Create: `include/crpc/memory.hpp`

**Interfaces:**
- Consumes: Task 1 的 `arena_resource` + 既有 3 个头。
- Produces: 一个 include 即可访问 `arena`、`arena_options`、`pool_allocator<T>`、`object_pool<T>`、`arena_resource`（均通过 `crpc::memory` 命名空间）。

- [ ] **Step 1: 写失败测试**：在 `tests/test_memory_pmr.cpp` 增加用例 `facade_header_exposes_all`：只 `#include <crpc/memory.hpp>` 的独立 TU 探针（可用 tests 内小文件 `tests/test_memory_facade.cpp`，同 glob 注册）；实例化 `arena`、`pool_allocator<int>`、`arena_resource`、`object_pool<int>` 各一个，断言编译并运行。
- [ ] **Step 2: 确认失败**：编译报 `crpc/memory.hpp: No such file`。
- [ ] **Step 3: 实现门面头**：`include/crpc/memory.hpp` 仅 4 行 include（arena.hpp / pool_allocator.hpp / arena_resource.hpp / object_pool.hpp）+ include guard + 简短注释；不定义任何类型。
- [ ] **Step 4: 通过**：构建 + `ctest -R "memory_pmr|memory_facade"` → 全绿。
- [ ] **Step 5: Commit**：`git commit -m "feat(memory): add unified crpc/memory.hpp facade"`。

### Task 3: 文档 + 强制索引（docs_lint 硬门）

**Files:**
- Create: `docs/memory.md`, `docs/memory.zh-CN.md`
- Modify: `docs/README.md`, `docs/README.zh-CN.md`, `docs/api/README.md`, `docs/api/README.zh-CN.md`

**Interfaces:**
- Consumes: Task 1-2 的 4 个类型。
- Produces: 中英文档，说明选型（arena/pool_allocator/arena_resource/object_pool 各自场景）、生命周期（reset 顺序）、线程模型（非线程安全）、统计接口；索引按 docs_lint 要求同步。

- [ ] **Step 1: 写文档**：`docs/memory.md` + `docs/memory.zh-CN.md`，每页顶部互链（英文页链中文、中文页链英文）；C++ fenced 块只使用真实 API 名（docs_lint 会校验）。内容覆盖：三者+pmr 的选择指南、`arena_resource` 的 bad_alloc/0 字节/对齐语义、reset 前销毁容器、非线程安全声明。
- [ ] **Step 2: 更新 docs 索引**：`docs/README.md` 索引表新增第 23 行（文字标题 Memory allocators，链接目标 `memory.md`）；`docs/README.zh-CN.md` 新增第 23 行（标题 内存分配器，目标 `memory.zh-CN.md`）。
- [ ] **Step 3: 更新 api 索引**：`docs/api/README.md` 的 `### crpc/memory` 段补 `memory/arena_resource.hpp` 与根级 `memory.hpp` 两个条目（路径字面 `include/crpc/memory/...` 与 `include/crpc/memory.hpp` 必须出现）；`docs/api/README.zh-CN.md` 同样处理。
- [ ] **Step 4: 验证 docs_lint**：`ctest --test-dir .build-final-audit\build\x64-Release -R docs_lint --output-on-failure` → 全绿（若失败按报错补索引）。
- [ ] **Step 5: Commit**：`git commit -m "docs(memory): add allocator guide and update required indexes"`。

### Task 4: 全量验证 + 三编译器 C0

**Files:** 无代码改动（仅验证）。

- [ ] **Step 1: 全树 MSVC Release**：`powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1 -Config Release -Arch x64 -BuildRoot .build-final-audit` → failures=0 warnings=0。
- [ ] **Step 2: 全量 ctest**：`ctest --test-dir .build-final-audit\build\x64-Release -j 8 --output-on-failure` → 全绿（计数含新增 2 测试）。
- [ ] **Step 3: GCC + clang**：WSL 对 `.build-cross-gcc`/`.build-cross-clang` 增量构建 + `ctest --test-dir ... -j 8` → 全绿、零警告。
- [ ] **Step 4: 变异复验**：对 M1/M2/M3 三处变异在 MSVC 与 GCC 各跑一次（红→恢复绿），确认无假绿。
- [ ] **Step 5: Commit（如有文档/索引修补）**：`git commit -m "chore: finalize allocator system verification"`。
