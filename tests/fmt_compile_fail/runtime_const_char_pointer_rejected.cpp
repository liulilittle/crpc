#include <crpc/text/fmt.hpp>

int main() {
    const char* pattern = "{0}";
    (void)crpc::text::format(pattern, 1);
}
