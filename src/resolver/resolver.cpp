// ============================================================
// XPM — Dependency Resolver v1.0.0
// Backtracking constraint solver for version resolution
// ============================================================
#include "../../include/xpm/resolver.hpp"
#include <sstream>
#include <iostream>
#include <algorithm>
#include <stdexcept>

namespace xpm {

// ── Version parsing ───────────────────────────────────────────
std::optional<Version> Version::parse(const std::string& s) {
    if (s.empty() || s == "*" || s == "latest") return Version{0,0,0};
    Version v;
    std::string clean = s;
    // strip leading =,>,< for parsing (constraint handles those)
    while (!clean.empty() && (clean[0]=='>'||clean[0]=='<'||
                               clean[0]=='='||clean[0]=='~'||clean[0]=='^'))
        clean.erase(clean.begin());

    std::istringstream ss(clean);
    std::string part;
    int idx = 0;
    while (std::getline(ss, part, '.') && idx < 3) {
        // Strip pre-release suffix
        size_t dash = part.find('-');
        std::string num = (dash != std::string::npos) ? part.substr(0, dash) : part;
        if (dash != std::string::npos && idx == 2) v.pre = part.substr(dash + 1);

        if (num.empty() || num == "*") { idx++; continue; }
        try {
            uint32_t n = std::stoul(num);
            if (idx == 0) v.major = n;
            else if (idx == 1) v.minor = n;
            else v.patch = n;
        } catch (...) { return std::nullopt; }
        idx++;
    }
    return v;
}

bool Version::operator<(const Version& o) const {
    if (major != o.major) return major < o.major;
    if (minor != o.minor) return minor < o.minor;
    if (patch != o.patch) return patch < o.patch;
    // pre-release < release
    if (pre.empty() && !o.pre.empty()) return false;
    if (!pre.empty() && o.pre.empty()) return true;
    return pre < o.pre;
}
bool Version::operator==(const Version& o) const {
    return major==o.major && minor==o.minor && patch==o.patch && pre==o.pre;
}
std::string Version::to_string() const {
    std::string s = std::to_string(major) + "." +
                    std::to_string(minor) + "." +
                    std::to_string(patch);
    if (!pre.empty()) s += "-" + pre;
    return s;
}

// ── Version constraint ────────────────────────────────────────
VersionConstraint VersionConstraint::any() {
    VersionConstraint c; c.op = Op::Wildcard; return c;
}

VersionConstraint VersionConstraint::parse(const std::string& raw) {
    VersionConstraint c;
    std::string s = raw;
    while (!s.empty() && s.back() == ' ') s.pop_back();
    while (!s.empty() && s.front() == ' ') s.erase(s.begin());

    if (s.empty() || s == "*" || s == "latest") {
        c.op = Op::Wildcard; return c;
    }
    if (s[0] == '^') { c.op = Op::Caret; s.erase(s.begin()); }
    else if (s[0] == '~') { c.op = Op::Tilde; s.erase(s.begin()); }
    else if (s.size() >= 2 && s[0] == '>' && s[1] == '=') { c.op = Op::Gte; s = s.substr(2); }
    else if (s.size() >= 2 && s[0] == '<' && s[1] == '=') { c.op = Op::Lte; s = s.substr(2); }
    else if (s[0] == '>') { c.op = Op::Gt; s.erase(s.begin()); }
    else if (s[0] == '<') { c.op = Op::Lt; s.erase(s.begin()); }
    else if (s[0] == '=') { c.op = Op::Exact; s.erase(s.begin()); }
    else { c.op = Op::Exact; }

    while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    auto ver = Version::parse(s);
    if (ver) c.version = *ver;
    return c;
}

bool VersionConstraint::matches(const Version& v) const {
    switch (op) {
        case Op::Wildcard: return true;
        case Op::Exact:    return v == version;
        case Op::Gte:      return v >= version;
        case Op::Lte:      return v <= version;
        case Op::Gt:       return v >  version;
        case Op::Lt:       return v <  version;
        case Op::Caret:
            // ^1.2.3 → >=1.2.3 <2.0.0 (semver compatible)
            if (version.major > 0)
                return v >= version && v.major == version.major;
            if (version.minor > 0)
                return v >= version && v.major == 0 && v.minor == version.minor;
            return v >= version && v.major == 0 && v.minor == 0;
        case Op::Tilde:
            // ~1.2.3 → >=1.2.3 <1.3.0
            return v >= version && v.major == version.major
                                && v.minor == version.minor;
    }
    return false;
}

std::string VersionConstraint::to_string() const {
    switch (op) {
        case Op::Wildcard: return "*";
        case Op::Exact:    return version.to_string();
        case Op::Gte:      return ">=" + version.to_string();
        case Op::Lte:      return "<=" + version.to_string();
        case Op::Gt:       return ">"  + version.to_string();
        case Op::Lt:       return "<"  + version.to_string();
        case Op::Caret:    return "^"  + version.to_string();
        case Op::Tilde:    return "~"  + version.to_string();
    }
    return "*";
}

// ── Resolver ─────────────────────────────────────────────────
Resolver::Resolver(RegistryManager& rm) : rm_(rm) {}

bool Resolver::satisfies_all(
        const std::string& version_str,
        const std::vector<VersionConstraint>& constraints) const {
    auto ver = Version::parse(version_str);
    if (!ver) return false;
    return std::all_of(constraints.begin(), constraints.end(),
        [&](const VersionConstraint& c){ return c.matches(*ver); });
}

void Resolver::collect_constraints(
        const std::string& name,
        const DepSpec& spec,
        std::map<std::string, DepNode>& graph,
        const std::string& requirer,
        int depth,
        std::set<std::string>& visiting,
        std::vector<ResolveError>& errors) {

    if (depth > 32) {
        errors.push_back({ResolveError::Kind::CyclicDep, name,
                          "Dependency depth exceeded (cyclic?)"});
        return;
    }

    if (visiting.count(name)) return; // already being processed
    visiting.insert(name);

    // Add constraint to graph node
    DepNode& node = graph[name];
    node.name = name;

    VersionConstraint c;
    if (spec.kind == DepSpec::Kind::Registry) {
        c = VersionConstraint::parse(spec.version);
    } else {
        c = VersionConstraint::any(); // path/git: no version constraint
    }
    node.constraints.push_back(c);

    // Fetch available versions if not already fetched
    if (node.available_versions.empty() &&
        spec.kind == DepSpec::Kind::Registry) {
        if (progress_) progress_(name, "fetching metadata...");

        auto& client = rm_.get(spec.registry);
        auto meta = client.fetch_meta(name);
        if (meta) {
            node.available_versions = meta->all_versions;
        } else {
            errors.push_back({ResolveError::Kind::NetworkError, name,
                              "Could not fetch metadata for '" + name + "'"});
        }
    } else if (spec.kind == DepSpec::Kind::Path) {
        // path dep: version = "0.0.0" (local)
        node.available_versions = {"0.0.0"};
        node.resolved_version   = "0.0.0";
    } else if (spec.kind == DepSpec::Kind::Git) {
        node.available_versions = {"0.0.0-git"};
        node.resolved_version   = "0.0.0-git";
    }

    visiting.erase(name);
}

bool Resolver::backtrack_solve(
        std::map<std::string, DepNode>& graph,
        std::vector<std::string>& order,
        size_t idx,
        std::vector<ResolveError>& errors) {

    if (idx == order.size()) return true; // all resolved

    const std::string& name = order[idx];
    DepNode& node = graph[name];

    if (!node.resolved_version.empty()) {
        // Already resolved (path/git)
        return backtrack_solve(graph, order, idx + 1, errors);
    }

    // Sort available versions descending (prefer latest)
    auto versions = node.available_versions;
    std::sort(versions.begin(), versions.end(),
        [](const std::string& a, const std::string& b) {
            auto va = Version::parse(a);
            auto vb = Version::parse(b);
            if (!va || !vb) return false;
            return *vb < *va; // descending
        });

    for (auto& ver : versions) {
        if (satisfies_all(ver, node.constraints)) {
            node.resolved_version = ver;
            if (progress_) progress_(name, "resolved → " + ver);
            if (backtrack_solve(graph, order, idx + 1, errors))
                return true;
            node.resolved_version = ""; // backtrack
        }
    }

    // No compatible version found
    std::string constraint_str;
    for (auto& c : node.constraints) {
        if (!constraint_str.empty()) constraint_str += ", ";
        constraint_str += c.to_string();
    }
    errors.push_back({
        ResolveError::Kind::NoVersionFound, name,
        "No version of '" + name + "' satisfies constraints: " + constraint_str
    });
    return false;
}

ResolveResult Resolver::resolve(const Manifest& manifest, bool include_dev) {
    ResolveResult result;
    std::map<std::string, DepNode> graph;
    std::set<std::string> visiting;

    // Collect constraints from direct deps
    for (auto& [name, spec] : manifest.dependencies) {
        collect_constraints(name, spec, graph, "root", 0,
                            visiting, result.errors);
    }
    if (include_dev) {
        for (auto& [name, spec] : manifest.dev_dependencies) {
            graph[name].dev_only = true;
            collect_constraints(name, spec, graph, "root", 0,
                                visiting, result.errors);
        }
    }

    if (!result.errors.empty()) return result;

    // Topological order for backtracking
    std::vector<std::string> order;
    for (auto& [n, _] : graph) order.push_back(n);
    std::sort(order.begin(), order.end());

    bool solved = backtrack_solve(graph, order, 0, result.errors);
    result.ok = solved && result.errors.empty();

    if (result.ok) {
        for (auto& [name, node] : graph)
            result.resolved[name] = node.resolved_version;
    }
    return result;
}

ResolveResult Resolver::update(const Manifest& manifest,
                                const Lockfile& existing_lock,
                                const std::vector<std::string>& only_packages) {
    // Update: same as resolve, but for packages NOT in only_packages,
    // pin the existing locked version.
    Manifest patched = manifest;

    if (!only_packages.empty()) {
        // Pin all deps not in the update list to their locked versions
        for (auto& [name, spec] : patched.dependencies) {
            if (std::find(only_packages.begin(), only_packages.end(), name)
                    == only_packages.end()) {
                auto locked = existing_lock.find(name);
                if (locked) {
                    patched.dependencies[name] =
                        DepSpec::from_version("=" + locked->version);
                }
            }
        }
    }

    return resolve(patched, false);
}

Lockfile ResolveResult::to_lockfile(RegistryManager& rm) const {
    Lockfile lf;
    for (auto& [name, version] : resolved) {
        LockedPackage pkg;
        pkg.name    = name;
        pkg.version = version;
        // Try to get release info for checksum
        auto& client = rm.get();
        auto release = client.fetch_release(name, version);
        if (release) {
            pkg.source_url = release->xh_url;
            pkg.checksum   = "sha256:" + release->expected_sha256;
        }
        lf.packages.push_back(pkg);
    }
    lf.sort();
    return lf;
}

} // namespace xpm
