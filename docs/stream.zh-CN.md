# CRPC 推送流（push streams）

[English](stream.md) | **简体中文**

长生命周期字节流如何跑在复用的帧连接上：`push::stream_state` /
`stream_reader` / `writer` 三者与它们所依赖的 `push::stream_transport`
边界。DATA 帧与 END_STREAM 的线上约定以 [protocol.md](protocol.md) §19 为准；
本页描述编程契约。服务器推送主题（PUSH/PUSH_ACK、订阅、重放）见
protocol.md §19 与 `docs/api/README.md`。

## 目录

| # | 章节 |
|---|---|
| [1](#s1) | 形态与所有权 |
| [2](#s2) | 状态机与错误 |
| [3](#s3) | 传输边界 |
| [4](#s4) | 背压与信用 |
| [5](#s5) | 线程安全 |
| [6](#s6) | 验证映射 |

## 1. 形态与所有权 <a id="s1"></a>

一条流是一个带 id 的逻辑字节流，由 DATA 帧加 END_STREAM 在连接的多路复用器上承载。

| 形态 | 发送 | 接收 |
|---|---|---|
| `client_streaming` | 一路流（请求体） | 一个响应；只有 `close()` 之后才允许读 |
| `server_streaming` | 一个响应流 | 一个请求 |
| `bidirectional` | 双向独立 | 双向独立 |

所有权：端点持有 `stream_state`；reader 与 writer 只引用它（不拥有）。
reader、其 writer 与共享状态同属一个 shard 线程，内部不加锁。

## 2. 状态机与错误 <a id="s2"></a>

```
读：  can_read  = 未取消 && !(形态==client_streaming && 本地未关闭)
写：  can_write = 未取消 && 本地未关闭
```

转移：`mark_local_close()`（writer `close()`）、`mark_remote_eof()`（reader 见到
END_STREAM）、`mark_reset(code)`（`reset()` 或端点对端 RST_STREAM）。

| 操作 | 错误 | 含义 |
|---|---|---|
| reset 后 `read_some` | `canceled`（或 reset 码） | 终态 |
| `client_streaming` 关闭前读 | `failed_precondition` | 方向尚未开放 |
| `read_some` 无缓冲帧 | `unavailable` | 可读时重试 |
| 端点结束流 | `eof` | 与 `canceled` 严格区分 |
| 关闭后 `write` | `failed_precondition` | 方向已关闭 |
| reset 后 `write` | `canceled` | 终态 |
| 传输无法入队时 `close()` | `resource_exhausted` | 流保持打开，重试 |

`close()` 与 `reset()` 幂等：再次调用为空操作（或返回同一终态）。
`read_exact` 在 `read_some` 上循环直到目标写满或首个错误；零长度读以
`unavailable` 报告而非空转。

## 3. 传输边界 <a id="s3"></a>

`stream_transport` 是连接的多路复用器；reader/writer 从不直接触碰帧或发送环。

| 方法 | 契约 |
|---|---|
| `pull(stream_id, payload, error)` | 借用下一个 DATA 载荷；该 span 在同一流的下次 `pull` 前有效 |
| `send_credit(stream_id)` | 端点流控窗口当前允许发送的字节数 |
| `send(stream_id, data)` | 至多接收 `data.size()`；短计数（含 0）即背压 |
| `send_end(stream_id)` | 入队 END_STREAM；`false` 表示环满，重试 |
| `release_read_credit(stream_id, bytes)` | 应用消费后归还入站信用；传输按需发 WINDOW_UPDATE |
| `send_reset(stream_id, code)` | 恰好一次发送 RST_STREAM/CANCEL；幂等 |

reader 消费载荷后按实际拷贝量调用 `release_read_credit`，故入站窗口跟随应用消费
而非帧到达。

## 4. 背压与信用 <a id="s4"></a>

背压显式且非致命：

- 写侧：`send` 只接收当前信用允许的量，调用方重试尾部；返回 0 是背压而非错误；
- 读侧：无缓冲的非阻塞读返回 `unavailable`；
- END_STREAM：环满时 `send_end` 返回 `false`/`resource_exhausted`，本地侧保持打开。

本层无隐藏阻塞、无无界缓冲：字节记账与环存储都在传输实现内。

## 5. 线程安全 <a id="s5"></a>

一个 shard 线程拥有 reader、其 writer 与共享状态。内部不加锁；跨线程移交由
shard runtime 负责（见 [architecture.md](architecture.md) §8）。

## 6. 验证映射 <a id="s6"></a>

| 行为 | 用例 |
|---|---|
| `read_some` / `read_exact` | `tests/test_push.cpp` `stream_read_some_and_exact` |
| `eof` 与 `canceled` 区分 | `stream_eof_vs_canceled` |
| 写背压（短计数） | `stream_writer_backpressure` |
| reset 幂等 | `stream_reset_idempotent` |
| 非法转移（方向/关闭） | `stream_illegal_transitions` |
| 各形态状态机 | `stream_shapes_state_machine` |

实现：`include/crpc/push/stream.hpp`、`src/push/stream.cpp`。
