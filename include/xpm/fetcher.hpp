#pragma once
// ============================================================
// XPM — Fetcher v1.0.0
// Downloads packages from registry with SHA256 verification,
// retry logic, progress display, and local cache integration.
// ============================================================
#include "registry.hpp"
#include "cache.hpp"
#include "lockfile.hpp"
#include <string>
#include <vector>
#include <functional>

namespace xpm {

struct FetchResult {
    bool        ok = false;
    std::string cached_path;   // absolute path to cached .xh
    std::string checksum;      // "sha256:<hex>"
    std::string error;
};

class Fetcher {
public:
    using ProgressFn = std::function<void(
        const std::string& name,
        const std::string& version,
        uint64_t bytes_done,
        uint64_t bytes_total)>;

    explicit Fetcher(Cache& cache, RegistryManager& rm,
                     int max_retries = 3, bool verbose = false);

    void set_progress(ProgressFn fn) { progress_ = std::move(fn); }
    void set_verbose(bool v)         { verbose_ = v; }

    // Fetch one package. Uses cache first; downloads if missing.
    FetchResult fetch(const std::string& registry,
                       const std::string& name,
                       const std::string& version,
                       const std::string& expected_cksum = "");

    // Fetch from an IndexEntry directly (preferred — has URL + checksum)
    FetchResult fetch_entry(const IndexEntry& entry,
                             const std::string& registry);

    // Fetch & install all packages in a lockfile into project modules/
    bool fetch_lockfile(const Lockfile& lf,
                         const std::string& project_dir = ".");

private:
    Cache&           cache_;
    RegistryManager& rm_;
    int              max_retries_;
    bool             verbose_;
    ProgressFn       progress_;

    bool download(const std::string& url,
                   const std::string& dest_path) const;
    bool verify_sha256(const std::string& file_path,
                        const std::string& expected_hex) const;
    bool is_html_error(const std::string& file_path) const;
};

} // namespace xpm
