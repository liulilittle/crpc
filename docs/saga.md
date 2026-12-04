# Sagas: compensation-based long-lived transactions

[简体中文](saga.zh-CN.md) | **English**

This page records the contract of the 1987 saga model, and states which parts
CRPC implements and which parts it does not. Every quoted sentence is copied
verbatim from the paper; the sources are listed in section 11.

## Contents

| # | Section |
|---|---|
| [1](#s1) | The problem the paper names |
| [2](#s2) | Definition |
| [3](#s3) | The execution guarantee |
| [4](#s4) | Compensation semantics |
| [5](#s5) | Backward and forward recovery |
| [6](#s6) | Primitives CRPC provides |
| [7](#s7) | What CRPC does not provide |
| [8](#s8) | Rules for building saga semantics on CRPC |
| [9](#s9) | Non-guarantees |
| [10](#s10) | Verification map |
| [11](#s11) | Sources and quote provenance |

## 1. The problem the paper names <a id="s1"></a>

> Long lived transactions (LLTs) hold on to database resources for relatively
> long periods of time, significantly delaying the termination of shorter and
> more common transactions.

A long-lived transaction is atomic in the usual sense, so its locks are held
until commit. Every shorter transaction that touches the same objects waits.

## 2. Definition <a id="s2"></a>

> Let us use the term saga to refer to a LLT that can be broken up into a
> collection of sub-transactions that can be interleaved in any way with other
> transactions.

Two restrictions separate a saga from a general nested transaction:

> (a) A saga only permits two levels of nesting: the top level saga and simple
> transactions, and
>
> (b) At the outer level full atomicity is not provided. That is, sagas may view
> the partial results of other sagas.

Consequence: a sub-transaction is a real transaction that preserves database
consistency on its own. The saga as a whole is not atomic, and its intermediate
states are visible to other transactions.

## 3. The execution guarantee <a id="s3"></a>

> Either the sequence T1, T2, ..., Tn (which is the preferable one) or the
> sequence T1, ..., Tj, Cj, ..., C1 for some 0 <= j < n will be executed.

The relation between the sub-transactions:

> However, unlike other transactions, the transactions in a saga are related to
> each other and should be executed as a (non-atomic) unit: any partial
> executions of the saga are undesirable, and if they occur, must be compensated
> for.

The guarantee is therefore not atomicity. It is: all sub-transactions commit, or
the committed prefix is undone by running one compensating transaction per
committed sub-transaction in reverse order.

## 4. Compensation semantics <a id="s4"></a>

> The compensating transaction undoes, from a semantic point of view, any of the
> actions performed by Ti, but does not necessarily return the database to the
> state that existed when the execution of Ti began.

The paper gives the reason the weaker statement is the only correct one:

> But Ci cannot simply store in the database the number of seats that existed
> when Ti ran because other transactions could have run between the time Ti
> reserved the seat and Ci canceled the reservation, and could have changed the
> number of reservations for this flight.

Consequences for any implementation:

- A compensation is a new forward transaction, not a rollback. Writing the
  pre-image of `Ti` back into the database is incorrect whenever another
  transaction touched the same object between `Ti` and `Ci`.
- A compensation must be written against the state observed at compensation
  time, and usually carries its own precondition check.
- A compensation can itself fail, and can itself need retrying. Section 9 of the
  paper treats that case separately and offers two options: alternate
  transactions in the sense of recovery blocks, or manual repair.

## 5. Backward and forward recovery <a id="s5"></a>

> For backward recovery the system needs compensating transactions, for forward
> recovery it needs save-points.

Forward recovery has an additional requirement that is easy to miss:

> For forward recovery, the SEC requires a reliable copy of the code for all
> missing transactions plus a save-point.

Backward recovery after a crash is defined by the log:

> If there is a missing end-saga entry, then the saga is aborted. By scanning the
> log the SEC discovers the identity of the last successfully executed and
> uncompensated transaction. Compensating transactions are run for this
> transaction and all preceeding ones.

`preceeding` is the paper's spelling; it is retained here so the sentence stays
verifiable against the source.

The saga execution component itself needs no concurrency control:

> Note that the SEC needs no concurrency control because the transactions it
> controls can be interleaved with other transactions.

## 6. Primitives CRPC provides <a id="s6"></a>

CRPC is a remote-call library, not a database. It provides the per-call
primitives a saga implementation needs at the call boundary. It does not provide
a saga execution component.

| Primitive | Location | Contract | Bound |
|---|---|---|---|
| Idempotency key `call_id` | `include/crpc/rpc/call.hpp:115-121` | The R6 triple `(client_id, client_epoch, seq)`, assigned once and reused unchanged on every retry. | Allocated by the caller. |
| Dedup table `dedup_table` | `include/crpc/rpc/dedup.hpp:141` | Fresh key runs the handler; in-flight duplicate is suspended until the leader publishes; completed success is replayed without running the handler. | `capacity` 4096, `entry_ttl` 300000 ms, `max_wait` 30000 ms, `max_cached_bytes` 16384 (`dedup.hpp:113-126`). |
| Retry policy `retry_policy` | `include/crpc/resilience/retry.hpp:69` | Three attempts, 2 ms base backoff, 200 ms cap, multiplier 2.0, jitter 0.2. | `unknown_side_effect` is retryable only when the call is idempotent (`retry.hpp:64-66`). |
| Retry budget `retry_budget` | `include/crpc/resilience/retry.hpp:109` | Shared token bucket, one deposit per logical call. | `ratio` 0.1, `capacity` 100, half-life 10 s. |
| Deadline | `include/crpc/rpc/call.hpp:187-190` | Absolute instant plus `has_deadline`. | Caller clock. |
| Error taxonomy | `include/crpc/error.hpp:33-85` | `unknown_side_effect` separates "the request was written and no reply arrived" from "the request never left". | Codes 0-22 (23 values). |

The dedup table's three claim outcomes are the call-boundary half of a saga
step: a step must execute once per key while the key is in the window, and a
retry of an already-completed step must return the first outcome rather than
execute again.

## 7. What CRPC does not provide <a id="s7"></a>

- **No saga execution component, no saga log, no save-point.** Nothing records
  which sub-transactions of a saga have committed. That record is the caller's
  responsibility, and section 8 rule R6 states the consequence.
- **No automatic compensation.** No code path maps a failed call to a
  compensating call.
- **No distributed transaction boundary.** Each CRPC call is an independent
  atomic unit at the server. A saga spanning several calls has no shared
  transaction identity beyond the `call_id` values the caller chooses.
- **No window longer than the dedup bounds.** The header states the limit
  explicitly: "After eviction or TTL expiry a replay re-executes: the
  exactly-once guarantee holds only inside the window `min(TTL, LRU lifetime)`"
  (`dedup.hpp:64-67`).
- **No cross-process dedup.** "The table is per process. ... Multiple server
  processes/nodes each dedup independently" (`dedup.hpp:72-75`).

## 8. Rules for building saga semantics on CRPC <a id="s8"></a>

R1. Model each sub-transaction as one CRPC call carrying a `call_id` that stays
fixed across retries. The header states the reason: the key "is reused unchanged
on every retry, so a server can deduplicate a replayed request"
(`call.hpp:115-117`).

R2. Model each compensation as a separate CRPC call. A compensation must itself
be idempotent or carry its own `call_id`; otherwise a lost reply followed by a
retry applies the compensation twice.

R3. Size the dedup window against the client's total retry budget. `dedup.hpp:64-67`
states the pairing requirement directly: the client's retry budget and the
server window "must be sized together". A retry that arrives after
`min(TTL, LRU lifetime)` re-executes the handler.

R4. Retry only calls declared idempotent. `default_retryable` returns true for
`unknown_side_effect` only when `idempotent` is true (`retry.hpp:64-66`), because
after the request was written the side effect may already exist.

R5. Rely on the tombstone rule for progress. A failed completion is cached as an
uncached tombstone, so a later replay re-executes rather than replaying the
failure (`dedup.hpp:28-34`). A saga that could never retry a failed step could
not make progress.

R6. Persist the committed-prefix record yourself. The paper's `begin-saga` /
`end-saga` log entries have no CRPC counterpart; without an external record, a
process restart cannot distinguish "step 3 committed" from "step 3 never ran".

R7. Run compensations in reverse commit order. CRPC provides no ordering
constraint between two independent calls; the order is the caller's.

## 9. Non-guarantees <a id="s9"></a>

| Statement | Status |
|---|---|
| A saga either fully commits or leaves no visible effect | Not provided. Intermediate states are visible, per the paper's restriction (b). |
| At-most-once execution of a step | Provided only inside `min(TTL, LRU lifetime)` and only within one process. |
| Compensation succeeds | Not provided. A compensation is an ordinary call subject to the same failures. |
| A crashed caller resumes the saga | Not provided. No log, no recovery component. |
| Cross-node exactly-once | Not provided. Routing a key to the same node is a load-balancer concern (`dedup.hpp:75`). |

## 10. Verification map <a id="s10"></a>

| Behaviour | Case |
|---|---|
| Same key executes once, later duplicate replays the cached response | `tests/test_rpc_dedup.cpp` `dedup_same_call_id_executes_once_and_replays` |
| Concurrent duplicates execute the handler once | `dedup_concurrent_duplicates_execute_once` |
| A failed call is not replayed | `dedup_failed_call_is_not_replayed` |
| An expired entry re-runs the handler | `dedup_expired_entry_reruns_handler` |
| Capacity is bounded | `dedup_capacity_is_bounded` |
| A table full of in-flight entries degrades to at-least-once | `dedup_table_full_of_inflight_bypasses` |
| A suspended duplicate is ended when the connection closes | `dedup_abandoned_waiter_gets_explicit_error` |
| `unknown_side_effect` requires idempotency | `tests/test_resilience.cpp` `retry_unknown_side_effect_requires_idempotency` |
| An exhausted budget stops retries | `retry_budget_exhaustion_stops_retries` |

## 11. Sources and quote provenance <a id="s11"></a>

- Garcia-Molina, H., Salem, K. *Sagas*. ACM SIGMOD International Conference on
  Management of Data, 1987. DOI [10.1145/38713.38742](https://doi.org/10.1145/38713.38742).
- Princeton technical report CS-TR-070-87 (January 1987):
  [070.pdf](https://www.cs.princeton.edu/techreports/1987/070.pdf).
- OCR full text used for verbatim comparison:
  [archive.org/stream/sagas_202207](https://archive.org/stream/sagas_202207/sagas_djvu.txt).

Quote provenance notes:

- The sentences in sections 1-5 were compared character by character against the
  archive.org OCR. Line breaks and the page hyphenation of the OCR were joined;
  no word was changed.
- The forward-recovery sentence in section 5 reads "plus a save-point." in the
  Princeton/archive.org text. The ACM landing page renders the same sentence
  through a separate OCR pass that emits "plus a save-point transaction and
  save-pomt order wlthm a pro cess"; that rendering is described here rather
  than quoted, because it is OCR noise, not the paper's wording.
- `Ti` / `Ci` appear in the OCR as `T;` / `C,;` in some places. The subscript
  form `Ti` / `Ci` is used in this page; the wording around it is unchanged.
