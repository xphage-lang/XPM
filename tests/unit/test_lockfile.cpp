#include "xpm/lockfile.hpp"
#include <cassert>
#include <iostream>
int main() {
    std::string src = "[[package]]\nname = \"net-http\"\nversion = \"1.2.0\"\nregistry = \"github\"\nchecksum = \"sha256:abc123\"\n\n[[package]]\nname = \"data-json\"\nversion = \"2.0.1\"\nregistry = \"github\"\ndeps = [\"net-http@1.2.0\"]\n";
    auto res = xpm::parse_lockfile(src);
    assert(res.ok);
    assert(res.lockfile.packages.size() == 2);
    assert(res.lockfile.has("net-http", "1.2.0"));
    auto pkg = res.lockfile.find("net-http");
    assert(pkg && pkg->checksum == "sha256:abc123");
    std::cout << "[PASS] test_lockfile\n";
}
