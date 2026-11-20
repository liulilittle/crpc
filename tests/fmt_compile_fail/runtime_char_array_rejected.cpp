#include <crpc/text/fmt.hpp>

int main() {
    char buffer[] = "{0}";
    (void)crpc::text::format(buffer, 1);
}
