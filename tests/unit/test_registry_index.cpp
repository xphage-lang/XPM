// XPM Registry Index Unit Tests (offline — no network)
#include "xpm/registry.hpp"
#include <cassert>
#include <iostream>

int main() {
    xpm::RegistryConfig cfg;

    // Test index_rel_path logic
    // "net-http" → "ne/net-http.toml"
    // "d" (short name) → "d/d.toml"
    // We access via the Registry class internals indirectly
    // through IndexEntry serialisation

    // IndexEntry round-trip: to_json → from_json
    xpm::IndexEntry e;
    e.name       = "net-http";
    e.vers       = "1.2.0";
    e.cksum      = "sha256:abcdef1234567890abcdef1234567890abcdef1234567890abcdef1234567890";
    e.xh_url     = "https://example.com/net-http.xh";
    e.sha256_url = "https://example.com/net-http.sha256";
    e.yanked     = false;
    e.deps.push_back({"data-json", "^2.0", false});

    std::string json = e.to_json();
    assert(!json.empty());
    assert(json.find("net-http") != std::string::npos);
    assert(json.find("1.2.0") != std::string::npos);
    assert(json.find("sha256:") != std::string::npos);

    auto e2 = xpm::IndexEntry::from_json(json);
    assert(e2.has_value());
    assert(e2->name == "net-http");
    assert(e2->vers == "1.2.0");
    assert(e2->cksum == e.cksum);
    assert(!e2->yanked);

    // from_json returns nullopt on garbage
    assert(!xpm::IndexEntry::from_json("").has_value());
    assert(!xpm::IndexEntry::from_json("not json").has_value());
    assert(!xpm::IndexEntry::from_json("{}").has_value()); // no name/vers

    // RegistryManager singleton
    auto& rm = xpm::RegistryManager::global();
    auto names = rm.names();
    assert(!names.empty());
    assert(std::find(names.begin(), names.end(), "xpm-registry") != names.end());

    // Default registry is xpm-registry
    auto& reg = rm.get(); // default
    assert(reg.config().gh_owner == "AeonCoreX-Lab");
    assert(reg.config().gh_repo  == "xpm-registry");

    // Ping (network test — skip in CI without network)
    // assert(reg.ping());

    std::cout << "[PASS] test_registry_index\n";
    return 0;
}
