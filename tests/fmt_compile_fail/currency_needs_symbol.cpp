#include <crpc/text/fmt.hpp>

int main() {
    (void)crpc::text::format(CRPC_FMT("{0:C2}"), 1.5);
}
