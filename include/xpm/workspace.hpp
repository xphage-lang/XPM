#pragma once
// ============================================================
// XPM — Workspace v1.0.0
//
// A workspace groups multiple related packages (like a
// monorepo). All packages share a single xphage.lock.
//
// Root xphage.pkg:
//   [workspace]
//   members = ["packages/*", "tools/xpm-plugin"]
//   exclude = ["packages/archived-*"]
//
//   [workspace.dependencies]   # shared dep versions
//   net-http = "1.2.0"
// ============================================================
#include "manifest.hpp"
#include "lockfile.hpp"
#include <string>
#include <vector>
#include <optional>

namespace xpm {

struct WorkspaceMember {
    std::string path;        // directory path
    Manifest    manifest;
    bool        is_root = false;
};

struct Workspace {
    std::string              root_path;
    WorkspaceConfig          config;
    std::vector<WorkspaceMember> members;
    Lockfile                 shared_lock;

    // Find a member by package name
    std::optional<WorkspaceMember*> find_member(const std::string& name);

    // Get all member names
    std::vector<std::string> member_names() const;

    // Topological build order (respects inter-member dependencies)
    std::vector<std::string> build_order() const;
};

struct WorkspaceResult {
    bool      ok = false;
    Workspace workspace;
    std::vector<std::string> errors;
};

// Load workspace from a root manifest with [workspace] section
WorkspaceResult load_workspace(const std::string& root = ".");

// Resolve all member dependencies together
bool resolve_workspace(Workspace& ws);

} // namespace xpm
