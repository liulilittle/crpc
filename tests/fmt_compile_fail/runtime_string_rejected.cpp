#include <string>

#include <crpc/text/fmt.hpp>

int main() {
    std::string s = "{0}";
    (void)crpc::text::format(s, 1);
}
