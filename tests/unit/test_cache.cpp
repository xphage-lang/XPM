// XPM Cache Unit Tests
#include "xpm/cache.hpp"
#include "xpm/lockfile.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

int main() {
    // Use a temp dir for test cache
    std::string test_root = fs::temp_directory_path().string() + "/xpm_test_cache";
    xpm::Cache cache(test_root);

    // Should be empty
    assert(cache.list_all().empty());
    assert(!cache.has("github", "net-http", "1.0.0"));

    // Create a fake .xh file
    std::string fake_xh = test_root + "/fake.xh";
    fs::create_directories(test_root);
    { std::ofstream f(fake_xh); f << "// fake net-http.xh\npulse http_get(url) {}\n"; }

    // Store it
    bool stored = cache.store("github", "net-http", "1.0.0", fake_xh, "");
    assert(stored);
    assert(cache.has("github", "net-http", "1.0.0"));

    // Retrieve path
    auto path = cache.get_xh_path("github", "net-http", "1.0.0");
    assert(path.has_value());
    assert(fs::exists(*path));

    // List
    auto entries = cache.list_all();
    assert(entries.size() == 1);
    assert(entries[0].name == "net-http");
    assert(entries[0].version == "1.0.0");

    // Evict
    bool evicted = cache.evict("github", "net-http", "1.0.0");
    assert(evicted);
    assert(!cache.has("github", "net-http", "1.0.0"));

    // Clean up
    fs::remove_all(test_root);

    std::cout << "[PASS] test_cache\n";
    return 0;
}
