# 设计：让 CRPC 的 allocator 成体系

日期：2026-12-09
状态：设计定稿（builder check 已审阅；用户已 opt-out 提问，以下决策均为明示默认，可随时纠正）

## 意图与背景

用户要求："我们还要添加 allocator、啊，各种增强强大易用性成体系API基础设施功能。"

查证结果（`F:\crpc\.opencode\plan.md` 新需求阶段有完整证据）：

- `crpc::memory` 已有三件套：`arena`（bump 分配，97 行）、`pool_allocator<T>`（STL 容器适配器，112 行）、`object_pool<T>`（线程安全固定大小对象池，489 行）。
- 但全仓 `crpc/memory/` 只被测试和自身头文件引用——**产品代码零使用**；产品里的池（`op_pool`、`db::pool`、`http::client_pool`、`call_slot_pool` 等）都是各自实现的。
- 无 `std::pmr` 支持，无 memory/allocator 专题文档，无统一门面头。

所以真正的问题不是"没有 allocator"，而是"有组件但不成体系：不可发现、未接入标准生态、无文档、无产品落地"。

## 目标

1. 新增 `crpc::memory::arena_resource`：一个 header-only 的 `std::pmr::memory_resource` 子类，让 `std::pmr::vector/list/map/string` 等标准容器直接以 crpc arena 为后端。
2. 新增统一门面头 `crpc/memory.hpp`：一处 include 即可用齐 arena / pool_allocator / arena_resource / object_pool。
3. 新增专题文档（中英）：`docs/memory.md` + `docs/memory.zh-CN.md`，说明选择指南、生命周期、线程模型、统计。
4. 更新强制索引：`docs/README.md` + `README.zh-CN.md` + `docs/api/README.md` + `docs/api/README.zh-CN.md`（docs_lint 强制项）。
5. 测试：`tests/test_memory_pmr.cpp`（红→绿→变异）+ 全量 ctest + 三编译器 C0。

## 非目标 / 反目标

- 不做 thread-cache allocator / scoped stack allocator（新分配策略，改变生命周期契约，留后续阶段）。
- 不重写既有 3 个组件的语义；只做适配、门面、文档。
- **不在第一期改产品热路径池**（`op_pool`/`send_op_pool` 等）。理由：它们是高频路径且上一轮刚修复过资源回归，切换风险远大于"看起来成体系"的收益。产品落地作为第二阶段单独评估，须双审。

## 约束

- C++17；`std::pmr::memory_resource` 是 `<memory_resource>` 的 header-only 部分，无需额外链接旗标（builder check 已用 g++ 16.2 `-std=c++17 -Werror` 与 MSVC 14.44 `/std:c++17 /W4 /WX` 红证验证）。
- 项目规则：TDD（先红后绿）、变异红绿、C0 零错零警告、W5 证据。

## Approaches（三选一，已选 A）

- **A（推荐，已选）**：`arena_resource` + 统一门面 + 文档。复用现有 arena，不改既有类 ABI；新增 header-only 类，标准容器通过 pmr 直接用上。风险低、价值高、改动小。
- **B**：新增 thread-cache / scoped allocator 类型。价值高但需新建生命周期/线程契约，风险高，作为第二阶段。
- **C**：更大的通用基础类型层（result/expected/format 等）。与"allocator"主题偏离，范围过大，单独立项。

选择 A 的理由：现有 `pool_allocator` 只服务"带 allocator 模板参数"的容器，而 C++17 主流写法是 pmr；补上 `arena_resource` 才让"成体系 API 基础设施"真正可被标准库生态使用，且不破坏既有契约。原 plan.md 把"pmr 适配"归入 B 是分类误判——新增一个 header-only 子类不改任何既有 ABI，故归 A 合理（plan.md 已同步说明）。

## 设计决策（builder check 6 项拍板，明示默认）

1. **产品落地（原目标4 矛盾）**：第一期做 0 个产品子系统切换；把"产品可采用"作为门面+文档的成功标准。理由见非目标。
2. **线程契约**：`arena_resource` 非线程安全，沿用 arena 语义——每线程/每请求独占，跨线程需外部同步；**不内部加锁**（保持零开销与"复用 arena 不改语义"的承诺）。文档显式写明，避免误用 pmr 容器跨线程。
3. **落点/导出**：header-only 内联类，放 `include/crpc/memory/arena_resource.hpp`，**不加 CRPC_API、不加 .cpp**。理由：虚析构+纯虚函数的内联定义在头文件即 ODR 安全，避免 shared build 导出表与 ABI 声明复杂度；无 ABI 影响。
4. **reset 生命周期**：文档显式写明"先销毁所有使用该 resource 的 pmr 容器，再 `arena::reset()`"，否则悬垂（`arena.hpp:63-65` 的既有约束）。
5. **命名空间/构造**：`crpc::memory::arena_resource`；`explicit arena_resource(arena&) noexcept`，借用不拥有，删除拷贝（arena 不可复制）。
6. **索引强制项**：docs_lint 强制新文档进 `docs/README.md`/`README.zh-CN.md`、新公开头进 `docs/api/README.md`/`api/README.zh-CN.md`——列为强制任务项，非可选。

## 实现细节（S1–S6 已采纳）

- `do_allocate(bytes, alignment)`：转 `arena_->allocate(bytes, alignment)`；返回 nullptr（含 0 字节）时抛 `std::bad_alloc`（memory_resource 契约）。
- `do_deallocate` no-op；`do_is_equal` 按 arena 指针相等（与 pool_allocator equality 同型）。
- 门面头 `crpc/memory.hpp` 仅聚合 include 4 个头，本身不定义类型（措辞修正：arena_resource 是新类型，但门面不额外定义）。
- 测试 target 由 glob 自动注册（名为 `crpc_memory_pmr`，非 `crpc_test_` 前缀），文档不写死 target 名。
- 全量测试计数与三编译器为本机执行期核对项，不在设计文档写死数字。
