// C4 test helper: instantiated WITHOUT the `#define private public` hack so
// logger's private ctor/dtor keep their production (private) mangled names.
// The hack-enabled test TU takes the singleton from here instead of calling
// logger::instance() itself, which would emit public-mangled ctor/dtor refs
// that do not exist in crpc.lib.
#include <crpc/observability/log.hpp>

namespace crpc_test_c4 {
crpc::obs::logger* raw_logger_instance() { return &crpc::obs::logger::instance(); }
} // namespace crpc_test_c4
