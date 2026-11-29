#!/usr/bin/env python3
"""Generate the GitHub Actions build matrix from discovered C targets."""

import importlib.util
import json
from pathlib import Path


IMAGE_BY_GPIOD = {
    "v1": "debian:bookworm",
    "v2": "debian:trixie",
}

# debian:bookworm has no riscv64 image; Ubuntu 22.04 ships libgpiod 1.6.
IMAGE_OVERRIDE = {
    ("linux/riscv64", "v1"): "ubuntu:22.04",
}


def load_discover_module():
    module_path = Path(__file__).with_name("discover-targets.py")
    spec = importlib.util.spec_from_file_location("discover_targets", module_path)
    if spec is None or spec.loader is None:
        raise SystemExit(f"cannot load target discovery module: {module_path}")

    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main() -> None:
    discover_targets = load_discover_module().discover_targets
    repo_root = Path(__file__).resolve().parents[1]

    matrix = []
    for target in discover_targets(repo_root):
        gpiod = target["gpiod"]
        if gpiod == "compat":
            # Build both sides of common/gpiod_compat.h.
            variants = [
                {**target, "name": f"{target['name']}-gpiod-{v}", "gpiod": v}
                for v in ("v1", "v2")
            ]
        else:
            variants = [target]

        for variant in variants:
            key = (variant["arch"], variant["gpiod"])
            try:
                image = IMAGE_OVERRIDE.get(key) or IMAGE_BY_GPIOD[variant["gpiod"]]
            except KeyError as exc:
                raise SystemExit(
                    f"unsupported libgpiod API version: {variant['gpiod']}"
                ) from exc

            matrix.append({**variant, "image": image})

    print(f"matrix={json.dumps({'include': matrix}, separators=(',', ':'))}")


if __name__ == "__main__":
    main()
