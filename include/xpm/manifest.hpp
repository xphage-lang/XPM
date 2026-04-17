#pragma once
// ============================================================
// XPM — Manifest (xphage.pkg) v1.0.0
//
// Parses and represents the xphage.pkg project manifest.
// Format is TOML-like (custom lightweight parser — no deps).
//
// Example xphage.pkg:
//   [package]
//   name    = "my-app"
//   version = "1.0.0"
//   authors = ["AeonCoreX Lab"]
//   edition = "2025"
//
//   [dependencies]
//   net-http   = "1.2.0"
//   data-json  = { version = "2.0.0", registry = "myorg" }
//   math-basic = { path = "../math-basic" }
//   neural-bci = { git = "github.com/AeonCoreX-Lab/xpm-registry", tag = "neural-bci@1.0.0" }
//
//   [dev-dependencies]
//   xpm-test-utils = "0.1.0"
//
//   [build]
//   script = "build.xp0"
//
//   [features]
//   default  = ["net"]
//   net      = ["net-http"]
//   neural   = ["neural-bci", "neural-lsl"]
// ============================================================
#include <string>
#include <vector>
#include <map>
#include <optional>

namespace xpm {

// ── Dependency specification ──────────────────────────────────
struct DepSpec {
    // A dep can be specified as version string, path, or git source
    enum class Kind { Registry, Path, Git };
    Kind        kind    = Kind::Registry;

    // Registry dep
    std::string version;          // "1.2.0" | "*" | "latest" | ">=1.0.0"
    std::string registry;         // "" = default (github)

    // Path dep
    std::string path;             // relative path to package dir

    // Git dep
    std::string git_url;
    std::string git_tag;
    std::string git_branch;
    std::string git_rev;

    // Common
    bool        optional = false;
    std::vector<std::string> features; // required features

    static DepSpec from_version(std::string v) {
        DepSpec s; s.version = std::move(v); return s;
    }
    static DepSpec from_path(std::string p) {
        DepSpec s; s.kind = Kind::Path; s.path = std::move(p); return s;
    }
    static DepSpec from_git(std::string url, std::string tag = "") {
        DepSpec s; s.kind = Kind::Git;
        s.git_url = std::move(url); s.git_tag = std::move(tag);
        return s;
    }
    std::string to_string() const;
};

// ── [package] section ─────────────────────────────────────────
struct Package {
    std::string name;
    std::string version;
    std::vector<std::string> authors;
    std::string description;
    std::string license;
    std::string repository;
    std::string homepage;
    std::string readme;
    std::string edition = "2025";
    std::vector<std::string> keywords;
    std::vector<std::string> categories;

    bool valid() const { return !name.empty() && !version.empty(); }
};

// ── [build] section ──────────────────────────────────────────
struct BuildConfig {
    std::string script;      // build.xp0 or build.sh
    std::string out_dir;     // output directory override
    bool        native_llvm = true;
};

// ── [features] section ───────────────────────────────────────
using FeatureMap = std::map<std::string, std::vector<std::string>>;

// ── [workspace] section ───────────────────────────────────────
struct WorkspaceConfig {
    std::vector<std::string> members;  // glob patterns e.g. "packages/*"
    std::vector<std::string> exclude;
    std::map<std::string, DepSpec> deps; // workspace-level shared deps
};

// ── Full manifest ─────────────────────────────────────────────
struct Manifest {
    Package     package;
    BuildConfig build;
    FeatureMap  features;

    std::map<std::string, DepSpec> dependencies;
    std::map<std::string, DepSpec> dev_dependencies;
    std::map<std::string, DepSpec> build_dependencies;

    std::optional<WorkspaceConfig> workspace; // present in workspace roots

    bool is_workspace_root() const { return workspace.has_value(); }
    bool has_feature(const std::string& name) const {
        return features.count(name) > 0;
    }
};

// ── Parse errors ─────────────────────────────────────────────
struct ManifestError {
    std::string message;
    uint32_t    line = 0;
    enum class Kind { ParseError, MissingField, InvalidValue };
    Kind kind = Kind::ParseError;
};

struct ManifestResult {
    bool                       ok = false;
    Manifest                   manifest;
    std::vector<ManifestError> errors;
};

// ── API ───────────────────────────────────────────────────────
ManifestResult parse_manifest(const std::string& content,
                               const std::string& source = "xphage.pkg");
ManifestResult load_manifest(const std::string& path = "xphage.pkg");
bool           save_manifest(const Manifest& m, const std::string& path = "xphage.pkg");
Manifest       default_manifest(const std::string& name,
                                 const std::string& version = "0.1.0");
std::string    manifest_to_string(const Manifest& m);

} // namespace xpm
