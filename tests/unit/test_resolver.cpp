#include "xpm/resolver.hpp"
#include <cassert>
#include <iostream>
int main() {
    auto v1 = xpm::Version::parse("1.2.3"); assert(v1);
    auto v2 = xpm::Version::parse("0.10.0"); assert(v2);
    assert(*v1 > *v2);
    auto c1 = xpm::VersionConstraint::parse(">=1.0.0");
    assert(c1.matches(*v1));
    assert(!c1.matches(*xpm::Version::parse("0.9.0")));
    auto c2 = xpm::VersionConstraint::parse("^1.2.0");
    assert(c2.matches(*xpm::Version::parse("1.9.0")));
    assert(!c2.matches(*xpm::Version::parse("2.0.0")));
    auto c3 = xpm::VersionConstraint::parse("~1.2.0");
    assert(c3.matches(*xpm::Version::parse("1.2.5")));
    assert(!c3.matches(*xpm::Version::parse("1.3.0")));
    assert(xpm::VersionConstraint::any().matches(*v1));
    std::cout << "[PASS] test_resolver\n";
}
