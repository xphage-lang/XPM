#pragma once
// ============================================================
// XPM — Local Package Cache v1.0.0
//
// Default cache directory: ~/.xpm/cache/
//
// Layout:
//   ~/.xpm/
//   ├── cache/
//   │   ├── github/
//   │   │   ├── net-http/
//   │   │   │   ├── 1.2.0/
//   │   │   │   │   ├── net-http.xh         ← package source
//   │   │   │   │   ├── net-http.sha256     ← stored checksum
//   │   │   │   │   └── meta.toml           ← cached metadata
//   │   │   └── data-json/1.0.0/...
//   │   └── myorg/...
//   ├── registry-index/                      ← cached registry metadata
//   │   └── github.json
//   ├── registries.toml                      ← user registry config
//   └── config.toml                          ← XPM global config
// ============================================================
#include "lockfile.hpp"
#include <string>
#include <vector>
#include <optional>

namespace xpm {

// ── Cache entry ───────────────────────────────────────────────
struct CacheEntry {
    std::string registry;
    std::string name;
    std::string version;
    std::string xh_path;      // absolute path to .xh file
    std::string sha256;       // stored checksum
    uint64_t    size     = 0;
    bool        verified = false;
};

// ── Cache manager ─────────────────────────────────────────────
class Cache {
public:
    explicit Cache(std::string root = ""); // "" = ~/.xpm/cache

    // Check if package is cached and verified
    bool has(const std::string& registry,
             const std::string& name,
             const std::string& version) const;

    // Get path to cached .xh file (only if verified)
    std::optional<std::string> get_xh_path(const std::string& registry,
                                             const std::string& name,
                                             const std::string& version) const;

    // Store a downloaded .xh file in cache
    // Verifies SHA256 before storing. Returns false on mismatch.
    bool store(const std::string& registry,
               const std::string& name,
               const std::string& version,
               const std::string& src_xh_path,
               const std::string& expected_sha256 = "");

    // Install a cached package into a project's modules/ dir
    // Creates: modules/<name>/<name>.xh
    bool install_to(const std::string& registry,
                     const std::string& name,
                     const std::string& version,
                     const std::string& project_dir = ".");

    // Remove a specific version from cache
    bool evict(const std::string& registry,
               const std::string& name,
               const std::string& version);

    // Remove all cached versions of a package
    bool evict_all(const std::string& name);

    // Remove all cached entries (full clean)
    bool clean();

    // Remove cached entries not referenced by any project's lockfile
    size_t gc(const std::vector<std::string>& keep_lockfiles = {});

    // List all cached packages
    std::vector<CacheEntry> list_all() const;

    // Show cache disk usage
    uint64_t total_size() const;

    // Print cache summary
    void print_summary() const;

    std::string root() const { return root_; }

private:
    std::string root_;

    std::string entry_dir(const std::string& registry,
                           const std::string& name,
                           const std::string& version) const;
    bool verify_sha256(const std::string& file_path,
                        const std::string& expected) const;
};

} // namespace xpm
