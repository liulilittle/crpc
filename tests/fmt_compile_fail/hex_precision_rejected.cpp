#include <crpc/text/fmt.hpp>

int main() {
    (void)crpc::text::format(CRPC_FMT("{0:X2}"), 7);
}
