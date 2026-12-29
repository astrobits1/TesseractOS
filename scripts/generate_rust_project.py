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
    lib_roots = [source for source in sources if source.name == "lib.rs"]
    lib_dirs = [source.parent for source in lib_roots]
    standalone_roots = [
        source
        for source in sources
        if source.name != "lib.rs"
        and not any(source.is_relative_to(directory) for directory in lib_dirs)
    ]
    return sorted([*lib_roots, *standalone_roots])


def driver_name(root):
    relative_directory = root.parent.relative_to(ROOT / "drivers" / "rust")
    if len(relative_directory.parts) <= 1 and root.name != "lib.rs":
        return root.stem
    return root.parent.name


def main():
    rustc = os.environ.get("RUSTC", "rustc")
    sysroot = subprocess.check_output([rustc, "--print", "sysroot"], text=True).strip()
    crates = [
        crate("ckernel64", "build/rust-bindings/kernel64/lib.rs"),
        crate("clibfs", "build/rust-bindings/libfs/lib.rs"),
        crate("clibk", "build/rust-bindings/libk/lib.rs"),
        crate(
            "kernel64",
            "kernel64/rust/lib.rs",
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
        {"crate": 3, "name": "kernel64"},
    ]

    for root in driver_roots():
        crates.append(
            crate(
                driver_name(root),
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
