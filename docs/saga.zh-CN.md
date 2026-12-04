# Sagas：以补偿承载的长时事务

[English](saga.md) | **简体中文**

本页记录 1987 年 Saga 模型的契约，并逐条说明 CRPC 实现了哪一部分、未实现哪一部分。
所有引用的英文句子均逐字取自原论文，来源见第 11 节。

## 目录

| # | 章节 |
|---|---|
| [1](#s1) | 论文陈述的问题 |
| [2](#s2) | 定义 |
| [3](#s3) | 执行的保证 |
| [4](#s4) | 补偿的语义 |
| [5](#s5) | 两种恢复方式 |
| [6](#s6) | CRPC 提供的原语 |
| [7](#s7) | CRPC 不提供的部分 |
| [8](#s8) | 在 CRPC 上构造 saga 的规则 |
| [9](#s9) | 不构成保证的条目 |
| [10](#s10) | 验证对照 |
| [11](#s11) | 来源与引文核对 |

## 1. 论文陈述的问题 <a id="s1"></a>

> Long lived transactions (LLTs) hold on to database resources for relatively
> long periods of time, significantly delaying the termination of shorter and
> more common transactions.

长时事务按通常含义具备原子性，锁一直保持到提交。任何触及同一批对象的较短事务
都必须等待。

## 2. 定义 <a id="s2"></a>

> Let us use the term saga to refer to a LLT that can be broken up into a
> collection of sub-transactions that can be interleaved in any way with other
> transactions.

有两条限制把 saga 与一般嵌套事务区分开：

> (a) A saga only permits two levels of nesting: the top level saga and simple
> transactions, and
>
> (b) At the outer level full atomicity is not provided. That is, sagas may view
> the partial results of other sagas.

由此可推出两点。子事务本身是真实事务，单独执行时保持数据库一致性。saga 作为
一个单位不具备原子性，中间状态对别的事务可见。

## 3. 执行的保证 <a id="s3"></a>

> Either the sequence T1, T2, ..., Tn (which is the preferable one) or the
> sequence T1, ..., Tj, Cj, ..., C1 for some 0 <= j < n will be executed.

子事务之间的关系如下：

> However, unlike other transactions, the transactions in a saga are related to
> each other and should be executed as a (non-atomic) unit: any partial
> executions of the saga are undesirable, and if they occur, must be compensated
> for.

故保证的内容不是原子性。保证的内容是：全部子事务提交，或者按相反的提交次序，
为每一个已提交的子事务执行一个补偿事务，把已提交的那一段撤销掉。

## 4. 补偿的语义 <a id="s4"></a>

> The compensating transaction undoes, from a semantic point of view, any of the
> actions performed by Ti, but does not necessarily return the database to the
> state that existed when the execution of Ti began.

论文给出了较弱陈述为唯一正确陈述的理由：

> But Ci cannot simply store in the database the number of seats that existed
> when Ti ran because other transactions could have run between the time Ti
> reserved the seat and Ci canceled the reservation, and could have changed the
> number of reservations for this flight.

对任何实现都成立的推论：

1. 补偿是一个新的前向事务，不是回滚。把 `Ti` 的前像写回数据库，在 `Ti` 与 `Ci`
   之间有别的实务改过同一对象时即会出错。
2. 补偿必须针对补偿时刻观测到的状态编写，通常自带前置条件校验。
3. 补偿自身可能失败，也可能需要重试。论文第 9 节单独处理这种情形，给出两条出路：
   按恢复块写备用事务，或交由人工修复。

## 5. 两种恢复方式 <a id="s5"></a>

> For backward recovery the system needs compensating transactions, for forward
> recovery it needs save-points.

前向恢复还有一条附加要求，容易漏读：

> For forward recovery, the SEC requires a reliable copy of the code for all
> missing transactions plus a save-point.

崩溃后的后向恢复由日志判定：

> If there is a missing end-saga entry, then the saga is aborted. By scanning the
> log the SEC discovers the identity of the last successfully executed and
> uncompensated transaction. Compensating transactions are run for this
> transaction and all preceeding ones.

`preceeding` 是原文拼写，此处保留，以便逐字比对。

saga 执行部件自身不需要并发控制：

> Note that the SEC needs no concurrency control because the transactions it
> controls can be interleaved with other transactions.

## 6. CRPC 提供的原语 <a id="s6"></a>

CRPC 是远端调用库，不是数据库。CRPC 在调用边界上提供 saga 实现所需的逐调用原语，
不提供 saga 执行部件。

| 原语 | 位置 | 契约 | 上限 |
|---|---|---|---|
| 幂等键 `call_id` | `include/crpc/rpc/call.hpp:115-121` | R6 三元组 `(client_id, client_epoch, seq)`，创建时分配，每次重试原样复用。 | 由调用方分配 |
| 去重表 `dedup_table` | `include/crpc/rpc/dedup.hpp:141` | 新键执行 handler；同一键在途时挂起直到 leader 发布；已完成的成功响应直接重放，不再执行 handler。 | `capacity` 4096、`entry_ttl` 300000 ms、`max_wait` 30000 ms、`max_cached_bytes` 16384（`dedup.hpp:113-126`） |
| 重试策略 `retry_policy` | `include/crpc/resilience/retry.hpp:69` | 三次尝试、基数 2 ms、上限 200 ms、倍数 2.0、抖动 0.2。 | `unknown_side_effect` 仅在调用幂等时可重试（`retry.hpp:64-66`） |
| 重试预算 `retry_budget` | `include/crpc/resilience/retry.hpp:109` | 令牌桶，多线程共用同一份，每个逻辑调用存入一份。 | `ratio` 0.1、`capacity` 100、半衰期 10 s |
| 期限 | `include/crpc/rpc/call.hpp:187-190` | 单调时钟上的时刻，配 `has_deadline` 标志。 | 调用方时钟 |
| 错误分类 | `include/crpc/error.hpp:33-85` | `unknown_side_effect` 区分"请求已写出且未收到应答"与"请求未离开本机"。 | 码值 0-22（共 23 个） |

去重表的三种认领结果是 saga 单步在调用边界上的一半：一个单步在一个键的窗口内只
执行一次，对已完成单步的重试必须返回首次结果，不得再执行一次。

## 7. CRPC 不提供的部分 <a id="s7"></a>

1. 没有 saga 执行部件，没有 saga 日志，没有 save-point。没有任何位置记录一个
   saga 的哪些子事务已提交。该记录由调用方负责，第 8 节规则 R6 陈述此事的后果。
2. 没有自动补偿。没有代码路径把一次失败的调用映射为一个补偿调用。
3. 没有跨调用的统一事务边界。每个 CRPC 调用在服务端各自提交，彼此独立。跨多个
调用的 saga 除调用方自选的 `call_id` 之外没有公共事务标识。
4. 去重窗口不会长于去重表的上限。头文件写明该限制：`After eviction or TTL
   expiry a replay re-executes: the exactly-once guarantee holds only inside the
   window min(TTL, LRU lifetime)`（`dedup.hpp:64-67`）。
5. 没有跨进程去重。`The table is per process. ... Multiple server
   processes/nodes each dedup independently`（`dedup.hpp:72-75`）。

## 8. 在 CRPC 上构造 saga 的规则 <a id="s8"></a>

R1. 把每个子事务建模为一个 CRPC 调用，为该调用携带的 `call_id` 在重试期间保持
不变。头文件给出的理由：该键 `is reused unchanged on every retry, so a server
can deduplicate a replayed request`（`call.hpp:115-117`）。

R2. 把每个补偿建模为一个独立的 CRPC 调用。补偿自身必须幂等，或自带 `call_id`。
否则应答丢失后触发重试，补偿会被应用两次。

R3. 去重窗口的取值与客户端的总重试预算一并确定。`dedup.hpp:64-67` 直接写出这项
配对要求：客户端的重试预算与服务端窗口 `must be sized together`。晚于
`min(TTL, LRU lifetime)` 到达的重试会重新执行 handler。

R4. 只对声明为幂等的调用重试。`default_retryable` 仅在 `idempotent` 为真时对
`unknown_side_effect` 返回真（`retry.hpp:64-66`），理由是请求写出之后副作用可能
已经存在。

R5. 借助墓碑规则取得推进。失败的完成记录为不缓存的墓碑，故后续重放会重新执行，
不会重放那次失败（`dedup.hpp:28-34`）。一个永远不能重试失败单步的 saga 无法推进。

R6. 自行持久化"已提交前缀"的记录。论文中的 `begin-saga` / `end-saga` 日志条目
在 CRPC 中没有对应物。缺少外部记录时，进程重启无法区分"第 3 步已提交"与
"第 3 步从未运行"。

R7. 按提交次序的逆序执行补偿。CRPC 对两个互不相关的调用不提供任何次序约束，
次序由调用方确定。

## 9. 不构成保证的条目 <a id="s9"></a>

| 陈述 | 状态 |
|---|---|
| saga 或全部提交，或不留下可观察的中间状态 | 不提供。按论文的限制 (b)，中间状态可见 |
| 单步至多执行一次 | 仅在 `min(TTL, LRU lifetime)` 之内、且在同一进程内提供 |
| 补偿必然成功 | 不提供。补偿是普通调用，受同样的失败影响 |
| 调用方崩溃后可续做 saga | 不提供。无日志，无恢复部件 |
| 跨进程的恰好一次 | 不提供。把同一键路由到同一服务进程属负载分配职责（`dedup.hpp:75`） |

## 10. 验证对照 <a id="s10"></a>

| 行为 | 用例 |
|---|---|
| 同一键执行一次，后到的副本重放已缓存应答 | `tests/test_rpc_dedup.cpp` `dedup_same_call_id_executes_once_and_replays` |
| 并发副本只执行一次 handler | `dedup_concurrent_duplicates_execute_once` |
| 失败的调用不被重放 | `dedup_failed_call_is_not_replayed` |
| 过期条目重新执行 handler | `dedup_expired_entry_reruns_handler` |
| 容量有上限 | `dedup_capacity_is_bounded` |
| 表被在途条目占满时退化为至少一次 | `dedup_table_full_of_inflight_bypasses` |
| 连接关闭时挂起的副本被显式结束 | `dedup_abandoned_waiter_gets_explicit_error` |
| `unknown_side_effect` 需要幂等声明 | `tests/test_resilience.cpp` `retry_unknown_side_effect_requires_idempotency` |
| 预算耗尽后停止重试 | `retry_budget_exhaustion_stops_retries` |

## 11. 来源与引文核对 <a id="s11"></a>

- Garcia-Molina, H., Salem, K. *Sagas*. ACM SIGMOD International Conference on
  Management of Data, 1987. DOI [10.1145/38713.38742](https://doi.org/10.1145/38713.38742)。
- Princeton 技术报告 CS-TR-070-87（1987 年 1 月）：
  [070.pdf](https://www.cs.princeton.edu/techreports/1987/070.pdf)。
- 用于逐字比对的 OCR 全文：
  [archive.org/stream/sagas_202207](https://archive.org/stream/sagas_202207/sagas_djvu.txt)。

引文核对记录：

1. 第 1 至第 5 节的句子与 archive.org 的 OCR 全文逐字符比对。比对时把 OCR 的
   换行与页尾连字符接合，未改动任何词。
2. 第 5 节的前向恢复句在 Princeton 与 archive.org 文本中均为 `plus a
save-point.`。ACM 的 DOI 页面针对同一句给出另一份 OCR 结果，读作 `plus a
save-point transaction and save-pomt order wlthm a pro cess`。该结果在此仅作
描述、不作引用，理由是该项属 OCR 噪声，不是论文原文。
3. OCR 中 `Ti` / `Ci` 有若干处写作 `T;` / `C,;`。本页使用下标形式 `Ti` / `Ci`，
前后文字未改。
