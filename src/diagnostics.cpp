// CRPC -- readable error strings, classification predicates and the completion
// hook.
#include <crpc/diagnostics.hpp>

#include <atomic>
#include <memory>
#include <string>

#include <crpc/detail/atomic_shared_ptr.hpp>
#include <crpc/observability/interceptor.hpp>

namespace crpc {
namespace {

const char* to_origin_string(failure_origin origin) noexcept {
    switch (origin) {
    case failure_origin::local_lifecycle: return "local_lifecycle";
    case failure_origin::local_gate:       return "local_gate";
    case failure_origin::local_capacity:   return "local_capacity";
    case failure_origin::endpoint_open:    return "endpoint_open";
    case failure_origin::endpoint_pre_send: return "endpoint_pre_send";
    case failure_origin::endpoint_sent:    return "endpoint_sent";
    case failure_origin::remote:           return "remote";
    case failure_origin::timeout:          return "timeout";
    case failure_origin::cancel:           return "cancel";
    }
    // Only reachable for a value outside the enum; treat it as unknown rather
    // than returning nullptr into a std::string append.
    return "unknown";
}

} // namespace

std::string to_string(const rpc_error& err) {
    std::string out = crpc::to_string(err.code);
    out += ": ";
    out += err.message;
    out += " (origin=";
    out += to_origin_string(err.origin);
    out += ", attempts=";
    out += std::to_string(err.attempts);
    out += ")";
    return out;
}

bool is_local(const rpc_error& err) noexcept {
    switch (err.origin) {
    case failure_origin::local_lifecycle:
    case failure_origin::local_capacity:
        return true;
    default:
        return false;
    }
}

bool is_network(const rpc_error& err) noexcept {
    switch (err.origin) {
    case failure_origin::endpoint_pre_send:
    case failure_origin::endpoint_sent:
        return true;
    default:
        return false;
    }
}

bool is_timeout(const rpc_error& err) noexcept {
    return err.origin == failure_origin::timeout;
}

bool is_circuit_breaker(const rpc_error& err) noexcept {
    return err.origin == failure_origin::endpoint_open;
}

bool is_rate_limiter(const rpc_error& err) noexcept {
    return err.origin == failure_origin::local_gate;
}

bool is_fallback(const rpc_error& err) noexcept {
    // Ruling 16: a fallback that answers the call is a success and carries no
    // error, and there is no dedicated fallback origin, so this can only key on
    // `local_lifecycle`. It marks lifecycle-short-circuited errors, it is not a
    // true fallback detector (callers must read the fallback statistics for
    // that).
    return err.origin == failure_origin::local_lifecycle;
}

bool is_server(const rpc_error& err) noexcept {
    return err.origin == failure_origin::remote;
}

namespace diagnostics {
namespace {

// One process-wide hook, published as an immutable snapshot. The hook and its
// opaque cookie are packed into a single `shared_ptr` that is published with one
// atomic store and read with one atomic load, so a reader can never observe a
// hook paired with a cookie from a different installation (including a clear).
//
// The snapshot is held by the reader until the callback returns, so a hook that
// re-enters `set_completion_hook` or `on_completion` (including clearing itself)
// cannot free the snapshot underneath the in-flight callback. No library lock is
// held while the hook runs, so such re-entry cannot deadlock either. When no
// user hook is installed the empty snapshot is used, so the default hook falls
// back to the interceptor chain and a terminal `get()` with no observer takes no
// lock and allocates nothing on the read path.
struct completion_snapshot {
    completion_hook hook;
    void* self;
};

const std::shared_ptr<completion_snapshot> k_empty_snapshot{
    std::make_shared<completion_snapshot>(completion_snapshot{nullptr, nullptr})};

// Kept as a plain `shared_ptr` with free-function atomic load/store (via
// `detail::atomic_shared_ptr`) rather than `std::atomic<std::shared_ptr<T>>`:
// the latter has alignof 16 on MSVC x64 while the former has 8, which would make
// the layout depend on the consumer's language standard. See the comment in
// `detail/atomic_shared_ptr.hpp`.
detail::atomic_shared_ptr<completion_snapshot> g_hook_snapshot{k_empty_snapshot};

} // namespace

void set_completion_hook(completion_hook hook, void* self) noexcept {
    if (hook == nullptr) {
        g_hook_snapshot.store(k_empty_snapshot, std::memory_order_release);
        return;
    }
    g_hook_snapshot.store(std::make_shared<completion_snapshot>(
                              completion_snapshot{hook, self}),
                          std::memory_order_release);
}

bool has_completion_observer() noexcept {
    const std::shared_ptr<completion_snapshot> snapshot =
        g_hook_snapshot.load(std::memory_order_acquire);
    if (snapshot != nullptr && snapshot->hook != nullptr) {
        return true;
    }
    return obs::default_interceptor_chain() != nullptr;
}

void on_completion(const rpc_error& err) noexcept {
    // One acquire load takes the whole immutable (hook, self) pair. The local
    // shared_ptr keeps that snapshot alive until the callback returns, even if
    // the hook re-enters `set_completion_hook` (install or clear) meanwhile.
    const std::shared_ptr<completion_snapshot> snapshot =
        g_hook_snapshot.load(std::memory_order_acquire);
    if (snapshot != nullptr && snapshot->hook != nullptr) {
        snapshot->hook(err, snapshot->self);
        return;
    }
    // Default hook: trigger the installed observability interceptor chain, if
    // any. With no chain installed the notification is a no-op.
    obs::interceptor_chain* const chain = obs::default_interceptor_chain();
    if (chain == nullptr) {
        return;
    }
    obs::call_context context;
    context.set_error(err.code, err.message);
    (void)chain->run(obs::hook_point::after_call, context);
}

} // namespace diagnostics

} // namespace crpc
