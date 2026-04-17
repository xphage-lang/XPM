#include "../../include/xpm/workspace.hpp"
#include "../../include/xpm/manifest.hpp"
#include <filesystem>
#include <iostream>
namespace fs = std::filesystem;
namespace xpm {
std::optional<WorkspaceMember*> Workspace::find_member(const std::string& name) {
    for (auto& m : members) if (m.manifest.package.name == name) return &m;
    return std::nullopt;
}
std::vector<std::string> Workspace::member_names() const {
    std::vector<std::string> names;
    for (auto& m : members) names.push_back(m.manifest.package.name);
    return names;
}
std::vector<std::string> Workspace::build_order() const { return member_names(); }
WorkspaceResult load_workspace(const std::string& root) {
    WorkspaceResult result;
    auto mres = load_manifest(root + "/xphage.pkg");
    if (!mres.ok || !mres.manifest.is_workspace_root()) {
        result.errors.push_back("No [workspace] in " + root + "/xphage.pkg");
        return result;
    }
    result.workspace.root_path = root;
    result.workspace.config    = *mres.manifest.workspace;
    std::error_code ec;
    for (auto& pattern : mres.manifest.workspace->members) {
        std::string mpath = root + "/" + pattern;
        if (fs::is_directory(mpath, ec)) {
            auto mr = load_manifest(mpath + "/xphage.pkg");
            if (mr.ok) {
                WorkspaceMember wm; wm.path = mpath; wm.manifest = mr.manifest;
                result.workspace.members.push_back(wm);
            }
        }
    }
    result.ok = true;
    return result;
}
bool resolve_workspace(Workspace& ws) { return !ws.members.empty(); }
} // namespace xpm
