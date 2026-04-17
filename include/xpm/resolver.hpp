#pragma once
// ============================================================
// XPM — Dependency Resolver v1.0.0
//
// Implements a SAT-solver-inspired version resolver.
// Given the dependency graph declared in xphage.pkg,
// it finds a set of package versions satisfying all
// version constraints simultaneously.
//
// Algorithm:
//   1. Start with direct deps from manifest
//   2. Fetch metadata for each dep from registry
//   3. Build constraint graph (which version ranges are compatible)
//   4. Backtrack search to find a consistent assignment
//   5. Detect conflicts and report them clearly
//   6. Return resolved {name → version} map
// ============================================================
#include "manifest.hpp"
#include "lockfile.hpp"
#include "registry.hpp"
#include <string>
#include <vector>
#include <map>
#include <set>
#include <optional>
#include <functional>

namespace xpm {

// ── Version comparison ────────────────────────────────────────
struct Version {
    uint32_t major = 0;
    uint32_t minor = 0;
    uint32_t patch = 0;
    std::string pre;   // pre-release tag, e.g. "beta.1"
    std::string build; // build metadata

    static std::optional<Version> parse(const std::string& s);
    bool operator<(const Version& o)  const;
    bool operator==(const Version& o) const;
    bool operator<=(const Version& o) const { return *this < o || *this == o; }
    bool operator>=(const Version& o) const { return !(*this < o); }
    bool operator>(const Version& o)  const { return !(*this <= o); }
    std::string to_string() const;
};

// ── Version constraint ────────────────────────────────────────
struct VersionConstraint {
    enum class Op { Exact, Gte, Lte, Gt, Lt, Caret, Tilde, Wildcard };
    Op      op      = Op::Exact;
    Version version;

    bool matches(const Version& v) const;
    static VersionConstraint parse(const std::string& s);
    static VersionConstraint any();  // "*" or "latest"
    std::string to_string() const;
};

// ── Dependency node in the resolve graph ─────────────────────
struct DepNode {
    std::string name;
    std::vector<VersionConstraint> constraints; // accumulated from all requirers
    std::vector<std::string> available_versions; // from registry
    std::string resolved_version;
    bool        dev_only = false;
};

// ── Resolve error ─────────────────────────────────────────────
struct ResolveError {
    enum class Kind { NoVersionFound, VersionConflict, CyclicDep, NetworkError };
    Kind        kind;
    std::string package;
    std::string message;
    std::vector<std::string> conflict_chain; // who requires what
};

// ── Resolve result ────────────────────────────────────────────
struct ResolveResult {
    bool ok = false;
    std::map<std::string, std::string> resolved; // name → version
    std::vector<ResolveError>          errors;
    std::vector<std::string>           warnings;

    // Build a Lockfile from this result + fetched release info
    Lockfile to_lockfile(RegistryManager& rm) const;
};

// ── Resolver ─────────────────────────────────────────────────
class Resolver {
public:
    explicit Resolver(RegistryManager& rm);

    // Main entry point: resolve from a manifest
    ResolveResult resolve(const Manifest& manifest, bool include_dev = false);

    // Update: relax existing lock, find newer compatible versions
    ResolveResult update(const Manifest& manifest,
                          const Lockfile& existing_lock,
                          const std::vector<std::string>& only_packages = {});

    // Progress callback: called as each dep is being resolved
    using ProgressFn = std::function<void(const std::string& pkg, const std::string& status)>;
    void set_progress(ProgressFn fn) { progress_ = std::move(fn); }

    // Verbose logging
    void set_verbose(bool v) { verbose_ = v; }

private:
    RegistryManager& rm_;
    ProgressFn       progress_;
    bool             verbose_ = false;

    void collect_constraints(const std::string& name,
                              const DepSpec& spec,
                              std::map<std::string, DepNode>& graph,
                              const std::string& requirer,
                              int depth,
                              std::set<std::string>& visiting,
                              std::vector<ResolveError>& errors);

    bool backtrack_solve(std::map<std::string, DepNode>& graph,
                          std::vector<std::string>& order,
                          size_t idx,
                          std::vector<ResolveError>& errors);

    bool satisfies_all(const std::string& version,
                        const std::vector<VersionConstraint>& constraints) const;
};

} // namespace xpm
