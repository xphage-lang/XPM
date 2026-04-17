#include "xpm/manifest.hpp"
#include <cassert>
#include <iostream>
int main() {
    std::string src = "[package]\nname = \"test-pkg\"\nversion = \"1.2.3\"\nauthors = [\"Alice\"]\n\n[dependencies]\nnet-http = \"1.0.0\"\nlocal-lib = { path = \"../local-lib\" }\n";
    auto res = xpm::parse_manifest(src);
    assert(res.ok);
    assert(res.manifest.package.name == "test-pkg");
    assert(res.manifest.package.version == "1.2.3");
    assert(res.manifest.dependencies.count("net-http"));
    assert(res.manifest.dependencies.at("local-lib").kind == xpm::DepSpec::Kind::Path);
    auto s = xpm::manifest_to_string(res.manifest);
    auto r2 = xpm::parse_manifest(s);
    assert(r2.ok && r2.manifest.package.name == "test-pkg");
    std::cout << "[PASS] test_manifest\n";
}
