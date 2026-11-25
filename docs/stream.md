# CRPC push streams

[简体中文](stream.zh-CN.md) | **English**

How a long-lived byte stream is carried over the multiplexed frame connection:
the `push::stream_state` / `stream_reader` / `stream_writer` trio and the
`push::stream_transport` boundary they sit on. The wire side of DATA frames and
END_STREAM is normative in [protocol.md](protocol.md) §19; this page describes the
programming contract. For the server-push topics (PUSH/PUSH_ACK, subscriptions,
replay) see [protocol.md](protocol.md) §19 and `docs/api/README.md`.

## Contents

| # | Section |
|---|---|
| [1](#s1) | Shapes and ownership |
| [2](#s2) | State machine and errors |
| [3](#s3) | Transport boundary |
| [4](#s4) | Backpressure and credit |
| [5](#s5) | Thread safety |
| [6](#s6) | Verification map |

## 1. Shapes and ownership <a id="s1"></a>

A stream is one logical byte flow with an id, carried by DATA frames plus
END_STREAM on the connection's demultiplexer.

| Shape | Sends | Receives |
|---|---|---|
| `client_streaming` | one stream (the request body) | one response; reading is legal only after `close()` |
| `server_streaming` | one response stream | one request |
| `bidirectional` | both directions, independently | both directions |

Ownership: the endpoint owns a `stream_state`; the reader and writer hold a
reference to it (not ownership). A reader, its writer and their shared state
belong to one shard thread and are not internally synchronised.

## 2. State machine and errors <a id="s2"></a>

```
read:   can_read  = !canceled && !(shape==client_streaming && !local_closed)
write:  can_write = !canceled && !local_closed
```

Transitions: `mark_local_close()` (writer `close()`), `mark_remote_eof()`
(reader sees END_STREAM), `mark_reset(code)` (`reset()`, or a peer RST_STREAM).

| Operation | Error | Meaning |
|---|---|---|
| `read_some` after reset | `canceled` (or the reset code) | terminal |
| `read_some` before close in `client_streaming` | `failed_precondition` | direction not open yet |
| `read_some`, no frame buffered | `unavailable` | retry when readable |
| peer ended the stream | `eof` | distinct from `canceled` |
| `write` after close | `failed_precondition` | direction closed |
| `write` after reset | `canceled` | terminal |
| `close()` when the transport cannot enqueue | `resource_exhausted` | stream stays open, retry |

`close()` and `reset()` are idempotent: a second call is a no-op (or reports the
same terminal outcome). `read_exact` loops on `read_some` until the destination
is full or the first error; a zero-length read is reported as `unavailable`
rather than spinning.

## 3. Transport boundary <a id="s3"></a>

`stream_transport` is the connection demultiplexer; the reader/writer never touch
frames or the send ring directly.

| Method | Contract |
|---|---|
| `pull(stream_id, payload, error)` | borrows the next DATA payload; the span stays valid until the next `pull` on that stream |
| `send_credit(stream_id)` | bytes the peer's flow-control window currently allows |
| `send(stream_id, data)` | accepts up to `data.size()`; a short count (including 0) is backpressure |
| `send_end(stream_id)` | enqueues END_STREAM; `false` means the ring is full, retry |
| `release_read_credit(stream_id, bytes)` | returns inbound credit after the application consumed bytes; the transport emits WINDOW_UPDATE as appropriate |
| `send_reset(stream_id, code)` | sends RST_STREAM/CANCEL exactly once; idempotent |

The reader consumes a payload and calls `release_read_credit` for the copied
count, so the inbound window follows application consumption rather than frame
arrival.

## 4. Backpressure and credit <a id="s4"></a>

Backpressure is explicit and non-fatal:

- write side: `send` accepts only what the current credit allows; the caller
  retries the tail. A return of 0 is backpressure, not an error;
- read side: a non-blocking read with nothing buffered is `unavailable`;
- END_STREAM: `send_end` reports `false`/`resource_exhausted` when the ring is
  full and the local side stays open.

There is no hidden blocking and no unbounded buffering at this layer: the byte
accounting and ring storage live in the transport implementation.

## 5. Thread safety <a id="s5"></a>

One shard thread owns a reader, its writer and their shared state. No internal
lock is taken; cross-thread hand-off is the shard runtime's job (see
[architecture.md](architecture.md) §8).

## 6. Verification map <a id="s6"></a>

| Behaviour | Case |
|---|---|
| `read_some` / `read_exact` | `tests/test_push.cpp` `stream_read_some_and_exact` |
| `eof` vs `canceled` | `stream_eof_vs_canceled` |
| write backpressure (short count) | `stream_writer_backpressure` |
| reset idempotence | `stream_reset_idempotent` |
| illegal transitions (direction/closed) | `stream_illegal_transitions` |
| per-shape state machine | `stream_shapes_state_machine` |

Implementation: `include/crpc/push/stream.hpp`,
`src/push/stream.cpp`.
