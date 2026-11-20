#include <crpc/text/fmt.hpp>

int main() {
    (void)crpc::text::format(CRPC_FMT("ok {0:F2}"), 1.5);
}
