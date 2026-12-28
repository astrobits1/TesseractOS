#!/usr/bin/env python3
"""Generate rust-analyzer project metadata for kernel64 Rust drivers."""

import json
import os
import subprocess
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TARGET = "x86_64-unknown-none"
CFG = [
    'panic="abort"',
    'target_arch="x86_64"',
    'target_endian="little"',
    'target_env=""',
    'target_os="none"',
    'target_pointer_width="64"',
    'target_vendor="unknown"',
]


def crate(display_name, root_module, deps=()):
    return {
        "display_name": display_name,
        "root_module": root_module,
        "edition": "2021",
        "deps": list(deps),
        "cfg": CFG,
        "target": TARGET,
        "env": {},
        "is_proc_macro": False,
    }


def driver_roots():
    sources = sorted((ROOT / "drivers" / "rust").rglob("*.rs"))
    roots = []
    for directory in sorted({source.parent for source in sources}):
        local_sources = [source for source in sources if source.parent == directory]
        lib_root = directory / "lib.rs"
        if lib_root in local_sources:
            roots.append(lib_root)
        elif len(local_sources) == 1:
            roots.append(local_sources[0])
        else:
            rel_dir = directory.relative_to(ROOT)
            raise SystemExit(
                f"{rel_dir}: multiple Rust files require a lib.rs crate root"
            )
    return roots


def main():
    rustc = os.environ.get("RUSTC", "rustc")
    sysroot = subprocess.check_output([rustc, "--print", "sysroot"], text=True).strip()
    crates = [
        crate("ckernel64", "build/rust-bindings/kernel64/lib.rs"),
        crate("clibfs", "build/rust-bindings/libfs/lib.rs"),
        crate("clibk", "build/rust-bindings/libk/lib.rs"),
        crate(
            "librs",
            "kernel64/rust/librs/lib.rs",
            [
                {"crate": 0, "name": "ckernel64"},
                {"crate": 1, "name": "clibfs"},
                {"crate": 2, "name": "clibk"},
            ],
        ),
    ]
    dependencies = [
        {"crate": 0, "name": "ckernel64"},
        {"crate": 1, "name": "clibfs"},
        {"crate": 2, "name": "clibk"},
        {"crate": 3, "name": "librs"},
    ]

    for root in driver_roots():
        driver_dir = root.parent.relative_to(ROOT)
        crates.append(
            crate(
                driver_dir.name,
                root.relative_to(ROOT).as_posix(),
                dependencies,
            )
        )

    project = {"sysroot": sysroot, "crates": crates}
    (ROOT / "rust-project.json").write_text(
        json.dumps(project, indent=2) + "\n", encoding="utf-8"
    )


if __name__ == "__main__":
    main()
