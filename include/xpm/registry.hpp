#pragma once
// ============================================================
// XPM — Registry v2.0.0 (Fully Serverless, Automatic)
//
// Architecture: crates.io sparse index style on GitHub
//
// Registry repo: AeonCoreX-Lab/xpm-registry
//
// ┌──────────────────────────────────────────────────────┐
// │  xpm-registry/                                        │
// │  ├── index/           ← sparse JSON index (git)       │
// │  │   ├── ne/          ← first 2 chars of name         │
// │  │   │   └── net-http.json                            │
// │  │   ├── da/                                          │
// │  │   │   └── data-json.json                           │
// │  │   └── config.json  ← registry metadata             │
// │  └── .github/workflows/                               │
// │      └── validate.yml ← auto-validates on PR          │
// └──────────────────────────────────────────────────────┘
//
// Index served via raw.githubusercontent.com (CDN, unlimited)
// Packages (.xh) stored as GitHub Release assets
//
// ── PUBLISHING (zero manual steps, no gh CLI) ─────────────
//
//   xpm publish
//     → reads xphage.pkg
//     → reads GITHUB_TOKEN from env
//     → creates GitHub Release via REST API
//     → uploads .xh + .sha256 as release assets via REST API
//     → updates index JSON via GitHub Contents API (base64)
//     ✓ Fully automatic, fully free, fully serverless
//
// ── INSTALLING (fast, no rate limits) ─────────────────────
//
//   xpm install net-http
//     → fetches index/ne/net-http.json from raw.githubusercontent.com
//     → resolves version constraint
//     → downloads .xh from GitHub Release asset URL
//     → verifies SHA256
//     ✓ CDN-backed, no rate limits, no auth needed
// ============================================================
#include "manifest.hpp"
#include <string>
#include <vector>
#include <map>
#include <optional>
#include <functional>

namespace xpm {

// ── Index entry ───────────────────────────────────────────────
// One line of newline-delimited JSON per version in index/<2ch>/<n>.json
//
// Format (same approach as crates.io sparse index):
// {"name":"net-http","vers":"1.2.0","deps":[...],"cksum":"sha256:abc...",
//  "xh_url":"https://github.com/.../releases/download/net-http@1.2.0/net-http.xh",
//  "yanked":false}
struct IndexEntry {
    std::string name;
    std::string vers;       // version string "1.2.0"
    std::string cksum;      // "sha256:<hex64>"
    std::string xh_url;     // direct download URL for .xh file
    std::string sha256_url; // URL for .sha256 sidecar
    bool        yanked = false;

    struct Dep {
        std::string name;
        std::string req;         // constraint "^1.0.0"
        bool        optional = false;
    };
    std::vector<Dep> deps;

    // Serialize to one-line JSON
    std::string to_json() const;
    // Deserialize from one-line JSON
    static std::optional<IndexEntry> from_json(const std::string& line);
};

// ── Search result ─────────────────────────────────────────────
struct SearchResult {
    std::string name;
    std::string latest;
    std::string description;
    std::vector<std::string> keywords;
};

// ── Publish request ───────────────────────────────────────────
struct PublishRequest {
    std::string name;
    std::string version;
    std::string description;
    std::string license;
    std::string readme;
    std::string xh_path;        // path to .xh file on disk
    std::vector<std::string>            keywords;
    std::vector<IndexEntry::Dep>        deps;
};

struct PublishResult {
    bool        ok = false;
    std::string tag;             // "net-http@1.2.0"
    std::string release_url;     // https://github.com/.../releases/tag/...
    std::string error;
};

// ── Registry configuration ────────────────────────────────────
struct RegistryConfig {
    std::string name     = "xpm-registry";
    std::string gh_owner = "AeonCoreX-Lab";
    std::string gh_repo  = "xpm-registry";
    std::string branch   = "main";

    // CDN index URL (no auth, no rate limit)
    std::string index_url(const std::string& rel = "") const {
        return "https://raw.githubusercontent.com/"
             + gh_owner + "/" + gh_repo + "/" + branch
             + "/index" + (rel.empty() ? "" : "/" + rel);
    }
    // GitHub Releases download base
    std::string release_download(const std::string& tag,
                                  const std::string& file) const {
        return "https://github.com/" + gh_owner + "/" + gh_repo
             + "/releases/download/" + tag + "/" + file;
    }
    // GitHub REST API base
    std::string api(const std::string& endpoint = "") const {
        return "https://api.github.com/repos/"
             + gh_owner + "/" + gh_repo + endpoint;
    }
};

// ── Registry client ───────────────────────────────────────────
class Registry {
public:
    explicit Registry(RegistryConfig cfg = {});

    // ── Read ops (no auth, CDN-backed) ────────────────────────

    // Fetch all version entries for a package from index
    std::vector<IndexEntry> fetch_index(const std::string& name);

    // Resolve version constraint → best matching entry
    // constraint: "*" | "latest" | "1.2.3" | "^1.0" | ">=1.0.0" | ...
    std::optional<IndexEntry> resolve(const std::string& name,
                                       const std::string& constraint = "*");

    // Resolve to latest non-yanked version
    std::optional<IndexEntry> resolve_latest(const std::string& name);

    // Search (uses GitHub API releases list for fast results)
    std::vector<SearchResult> search(const std::string& query = "",
                                      int limit = 50);

    // ── Write ops (require GITHUB_TOKEN env var) ──────────────

    // Publish — fully automatic pipeline:
    //   Step 1: Validate token + package name availability
    //   Step 2: sha256_of_file(xh_path) → cksum
    //   Step 3: GitHub REST  POST /repos/.../releases → release_id, upload_url
    //   Step 4: GitHub Asset POST upload_url + xh file (multipart)
    //   Step 5: GitHub Asset POST upload_url + sha256 file
    //   Step 6: GitHub Contents API GET index/.. → existing content + sha
    //   Step 7: Append new IndexEntry line
    //   Step 8: GitHub Contents API PUT index/.. (base64 content + commit)
    //   → Done. No gh CLI, no manual steps.
    PublishResult publish(const PublishRequest& req);

    // Yank a version (update index, mark yanked=true)
    bool yank(const std::string& name, const std::string& version,
               const std::string& reason = "");

    // Un-yank
    bool unyank(const std::string& name, const std::string& version);

    // Check connectivity
    bool ping();

    // Verify a local .xh file matches its index checksum
    bool verify_local(const std::string& name, const std::string& version,
                       const std::string& xh_path);

    const RegistryConfig& config() const { return cfg_; }

private:
    RegistryConfig cfg_;
    std::string    token_;  // GITHUB_TOKEN

    // ── HTTP helpers (pure curl, no dependencies) ─────────────
    std::string http_get(const std::string& url,
                          bool auth = false) const;
    std::string http_post_json(const std::string& url,
                                const std::string& json_body) const;
    std::string http_put_json(const std::string& url,
                               const std::string& json_body) const;
    bool        http_upload_file(const std::string& upload_url,
                                  const std::string& file_path,
                                  const std::string& asset_name,
                                  const std::string& mime_type) const;

    // ── Index helpers ─────────────────────────────────────────
    // "net-http" → "ne/net-http.json"
    std::string index_rel_path(const std::string& name) const;

    // Fetch current index file from Contents API
    // Returns {content_decoded, file_sha} or {"",""}
    std::pair<std::string, std::string>
        fetch_index_raw(const std::string& name) const;

    // Write index file via Contents API (create or update)
    bool write_index(const std::string& name,
                      const std::string& content,
                      const std::string& file_sha,     // "" = create new
                      const std::string& commit_msg) const;

    // ── Crypto helpers ────────────────────────────────────────
    std::string sha256_file(const std::string& path) const;
    std::string base64_encode(const std::string& s) const;
    std::string base64_decode(const std::string& s) const;

    // ── Tiny JSON helpers ─────────────────────────────────────
    std::string json_get(const std::string& json,
                          const std::string& key) const;
    std::string json_escape(const std::string& s) const;
};

// ── Multi-registry manager ────────────────────────────────────
class RegistryManager {
public:
    static RegistryManager& global();

    void    add(const std::string& name, const RegistryConfig& cfg);
    void    remove(const std::string& name);
    void    set_default(const std::string& name);
    void    reset_default();  // → "xpm-registry"

    Registry& get(const std::string& name = "");  // "" = default
    std::vector<std::string> names() const;

    // Persist to ~/.xpm/registries.toml
    bool load(const std::string& path = "");
    bool save(const std::string& path = "") const;
    void print() const;

private:
    std::map<std::string, RegistryConfig> configs_;
    std::map<std::string, Registry>       clients_;
    std::string                           default_ = "xpm-registry";
};

} // namespace xpm
