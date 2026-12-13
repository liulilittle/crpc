// CRPC -- POSIX FD_SET out-of-bounds regression (N-01 / P1).
//
// On POSIX an fd_set is a fixed 1024-bit bitmap; FD_SET with fd >= FD_SETSIZE or
// a negative fd writes out of bounds. wait_ready() and wait_readable_two() used
// to call FD_SET on raw fds with no guard. These cases exercise the real product
// functions with genuine fds: fd=FD_SETSIZE must be rejected (return -1, errno
// EINVAL) without touching the bitmap, negative fd likewise, and fd=FD_SETSIZE-1
// must keep working. POSIX only (Winsock fd_set is a fd_count array, no bug).
#include "test_framework.hpp"

#include <crpc/config.hpp>

#if !defined(CRPC_OS_WINDOWS)

#include <sys/resource.h>
#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>

#include <crpc/error.hpp>
#include <crpc/net/address.hpp>

#include "../src/net/platform.hpp"

namespace crpc {
namespace net {
namespace detail {
// TEST-ONLY seam (defined in listener.cpp under CRPC_TESTING, POSIX only).
CRPC_API int wait_readable_two_for_test(native_socket first, native_socket second,
                                        std::chrono::nanoseconds timeout,
                                        bool& first_ready, bool& second_ready) noexcept;
} // namespace detail
} // namespace net
} // namespace crpc

namespace {

using crpc::net::detail::wait_kind;
using crpc::net::detail::wait_ready;

// Returns an open fd exactly equal to `target` (owned by the caller), or -1.
int open_fd_at(int target) {
    rlimit rl{};
    if (getrlimit(RLIMIT_NOFILE, &rl) == 0 &&
        static_cast<int>(rl.rlim_cur) <= target) {
        rl.rlim_cur = static_cast<rlim_t>(target) + 64;
        (void)setrlimit(RLIMIT_NOFILE, &rl);
    }
    const int base = ::open("/dev/null", O_RDONLY);
    if (base < 0) {
        return -1;
    }
    if (base == target) {
        return base;
    }
    const int exact = ::dup2(base, target);
    ::close(base);
    return exact == target ? exact : -1;
}

} // namespace

CRPC_TEST(fdset_wait_ready_rejects_fd_at_fd_setsize) {
    const int fd = open_fd_at(FD_SETSIZE);
    CRPC_REQUIRE(fd == FD_SETSIZE);
    errno = 0;
    const int rc = wait_ready(fd, wait_kind::read, std::chrono::nanoseconds::zero());
    CRPC_CHECK_EQ(-1, rc);
    CRPC_CHECK_EQ(EINVAL, errno);
    ::close(fd);
}

CRPC_TEST(fdset_wait_ready_rejects_negative_fd) {
    errno = 0;
    const int rc = wait_ready(-1, wait_kind::read, std::chrono::nanoseconds::zero());
    CRPC_CHECK_EQ(-1, rc);
    CRPC_CHECK_EQ(EINVAL, errno);
}

CRPC_TEST(fdset_wait_ready_accepts_fd_just_below_fd_setsize) {
    const int fd = open_fd_at(FD_SETSIZE - 1);
    CRPC_REQUIRE(fd == FD_SETSIZE - 1);
    errno = 0;
    const int rc = wait_ready(fd, wait_kind::read, std::chrono::nanoseconds::zero());
    CRPC_CHECK(rc == 0 || rc == 1);
    ::close(fd);
}

CRPC_TEST(fdset_wait_ready_write_branch_rejects_fd_at_fd_setsize) {
    const int fd = open_fd_at(FD_SETSIZE);
    CRPC_REQUIRE(fd == FD_SETSIZE);
    errno = 0;
    const int rc = wait_ready(fd, wait_kind::write,
                              std::chrono::nanoseconds::zero());
    CRPC_CHECK_EQ(-1, rc);
    CRPC_CHECK_EQ(EINVAL, errno);
    ::close(fd);
}

CRPC_TEST(fdset_wait_readable_two_rejects_large_first) {
    const int fd = open_fd_at(FD_SETSIZE);
    CRPC_REQUIRE(fd == FD_SETSIZE);
    bool first_ready = false;
    bool second_ready = false;
    errno = 0;
    const int rc = crpc::net::detail::wait_readable_two_for_test(
        fd, 0, std::chrono::nanoseconds::zero(), first_ready, second_ready);
    CRPC_CHECK_EQ(-1, rc);
    CRPC_CHECK_EQ(EINVAL, errno);
    ::close(fd);
}

CRPC_TEST(fdset_wait_readable_two_rejects_large_second) {
    const int fd = open_fd_at(FD_SETSIZE);
    CRPC_REQUIRE(fd == FD_SETSIZE);
    bool first_ready = false;
    bool second_ready = false;
    errno = 0;
    const int rc = crpc::net::detail::wait_readable_two_for_test(
        0, fd, std::chrono::nanoseconds::zero(), first_ready, second_ready);
    CRPC_CHECK_EQ(-1, rc);
    CRPC_CHECK_EQ(EINVAL, errno);
    ::close(fd);
}

CRPC_TEST(fdset_wait_readable_two_rejects_negative) {
    bool first_ready = false;
    bool second_ready = false;
    errno = 0;
    const int rc = crpc::net::detail::wait_readable_two_for_test(
        -1, 0, std::chrono::nanoseconds::zero(), first_ready, second_ready);
    CRPC_CHECK_EQ(-1, rc);
    CRPC_CHECK_EQ(EINVAL, errno);
}

CRPC_TEST(fdset_wait_readable_two_accepts_valid_pair) {
    int fds[2] = {-1, -1};
    if (::pipe(fds) != 0) {
        CRPC_CHECK(false);
        return;
    }
    bool first_ready = false;
    bool second_ready = false;
    const int rc = crpc::net::detail::wait_readable_two_for_test(
        fds[0], fds[1], std::chrono::nanoseconds::zero(), first_ready, second_ready);
    CRPC_CHECK(rc == 0 || rc == 1);
    ::close(fds[0]);
    ::close(fds[1]);
}

#endif // !CRPC_OS_WINDOWS

CRPC_TEST_MAIN()
