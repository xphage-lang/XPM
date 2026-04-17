<div align="center">

```
  ___  __ ____  __
 ( _ )/ _|  _ \|  \
  / _ \ |_| |_) | (
 \___/\__|____/|__/  v1.0.0
```

# XPM — X-Phage Package Manager

**The official package manager for X-Phage**
*Like Cargo for Rust — standalone, fast, registry-native*

[![Build](https://github.com/AeonCoreX-Lab/XPM/actions/workflows/ci.yml/badge.svg)](https://github.com/AeonCoreX-Lab/XPM/actions)
[![Release](https://img.shields.io/github/v/release/AeonCoreX-Lab/XPM)](https://github.com/AeonCoreX-Lab/XPM/releases/latest)

</div>

---

## Install

```bash
curl -sL https://raw.githubusercontent.com/AeonCoreX-Lab/xpm/main/scripts/install.sh | bash
```

## Quick Start

```bash
xpm init my-app          # Create new project
xpm install net-http     # Install latest version
xpm install data-json@2.0.0  # Specific version
xpm update               # Update all dependencies
xpm publish              # Publish to registry
```

## Repository Structure

```
xpm/
├── include/xpm/
│   ├── xpm.hpp          # Master header
│   ├── manifest.hpp     # xphage.pkg parser
│   ├── lockfile.hpp     # xphage.lock parser
│   ├── registry.hpp     # Registry client (GitHub Releases)
│   ├── resolver.hpp     # Dependency resolver (SAT-style)
│   ├── cache.hpp        # Local package cache (~/.xpm/cache)
│   └── workspace.hpp    # Multi-package workspace
│
├── src/
│   ├── cli/main.cpp     # CLI entry point
│   ├── manifest/        # Manifest parser
│   ├── lockfile/        # Lockfile parser/writer
│   ├── resolver/        # Version constraint solver
│   ├── registry/        # GitHub API + custom registries
│   ├── fetcher/         # Download + SHA256 + retry
│   ├── cache/           # Local cache manager
│   ├── workspace/       # Workspace resolution
│   ├── auth/            # Token management
│   └── builder/         # Compiler invocation
│
├── tests/
│   ├── unit/            # Unit tests (no network)
│   └── integration/     # Integration tests
│
└── CMakeLists.txt
```

## Commands

| Command | Description |
|---------|-------------|
| `xpm init [name]` | Create new project + xphage.pkg |
| `xpm install [pkg[@ver]]` | Install dependencies |
| `xpm update [pkg]` | Update to newer compatible versions |
| `xpm remove <pkg>` | Remove a package |
| `xpm publish` | Publish to registry |
| `xpm lock` | Regenerate xphage.lock |
| `xpm check` | Verify lockfile SHA256 integrity |
| `xpm search [query]` | Search registry |
| `xpm info <pkg>` | Show package metadata |
| `xpm list` | List installed packages |
| `xpm cache list` | Show local cache |
| `xpm cache clean` | Clear all cached packages |
| `xpm registry list` | Show configured registries |
| `xpm registry add <n> <url>` | Add private registry |

## xphage.pkg Format

```toml
[package]
name    = "my-app"
version = "1.0.0"
authors = ["Your Name"]
edition = "2025"

[dependencies]
net-http   = "1.2.0"
data-json  = { version = "2.0.0", registry = "myorg" }
local-math = { path = "../local-math" }
neural-bci = { git = "github.com/AeonCoreX-Lab/xpm-registry", tag = "neural-bci@1.0.0" }

[dev-dependencies]
xpm-test = "0.1.0"

[features]
default = ["net"]
net     = ["net-http"]
neural  = ["neural-bci", "neural-lsl"]

[workspace]
members = ["packages/*"]
```

## Registry

Default registry: [`AeonCoreX-Lab/xpm-registry`](https://github.com/AeonCoreX-Lab/xpm-registry)

Tag format: `<package-name>@<version>`
Assets: `<name>.xh` + `<name>.sha256`

## Building from Source

```bash
git clone https://github.com/AeonCoreX-Lab/xpm
cd xpm
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
sudo cmake --install build
```

## License

MIT — © AeonCoreX Lab
