#!/usr/bin/env python3
"""Prepare the pinned ARMSX2 Android dependencies for a native CMake build."""

from __future__ import annotations

import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXPECTED_ARMSX2 = "82ebc6e67e0362784e031b786cef1c755de454fb"


def run(command: list[str], *, cwd: Path) -> str:
    executable = command[0]
    if shutil.which(executable) is None:
        raise RuntimeError(f"Ferramenta obrigatória não encontrada no PATH: {executable}")
    print("+", " ".join(command), flush=True)
    completed = subprocess.run(
        command,
        cwd=cwd,
        check=True,
        text=True,
        stdout=subprocess.PIPE,
        stderr=None,
    )
    return completed.stdout.strip()


def main() -> int:
    armsx2 = ROOT / "external" / "ARMSX2"
    run(
        ["git", "submodule", "update", "--init", "--recursive", "--", "external/ARMSX2"],
        cwd=ROOT,
    )

    checked_out = run(["git", "rev-parse", "HEAD"], cwd=armsx2)
    if checked_out != EXPECTED_ARMSX2:
        raise RuntimeError(
            "A revisão do ARMSX2 não corresponde à revisão fixada no Droidsx2. "
            f"Esperada: {EXPECTED_ARMSX2}; encontrada: {checked_out}"
        )

    shaderc = (
        armsx2
        / "platforms"
        / "android"
        / "app"
        / "src"
        / "main"
        / "cpp"
        / "3rdparty"
        / "shaderc"
    )
    deps_file = shaderc / "DEPS"
    sync_script = shaderc / "utils" / "git-sync-deps"
    if not deps_file.is_file() or not sync_script.is_file():
        raise RuntimeError("A revisão fixada não contém o DEPS ou git-sync-deps esperado do shaderc.")

    deps_text = deps_file.read_text(encoding="utf-8")
    required = {
        "glslang": ("third_party/glslang", "glslang_revision"),
        "spirv-tools": ("third_party/spirv-tools", "spirv_tools_revision"),
        "spirv-headers": ("third_party/spirv-headers", "spirv_headers_revision"),
    }

    run([sys.executable, str(sync_script)], cwd=shaderc)

    for name, (relative_path, revision_key) in required.items():
        match = re.search(
            rf"'{re.escape(revision_key)}'\s*:\s*'([0-9a-f]{{40}})'",
            deps_text,
        )
        if match is None:
            raise RuntimeError(f"Não foi possível localizar {revision_key} no DEPS do shaderc.")

        dependency_dir = shaderc / relative_path
        if not dependency_dir.is_dir():
            raise RuntimeError(f"Dependência do shaderc ausente: {dependency_dir}")

        actual_revision = run(["git", "rev-parse", "HEAD"], cwd=dependency_dir)
        expected_revision = match.group(1)
        if actual_revision != expected_revision:
            raise RuntimeError(
                f"{name} está na revisão {actual_revision}, mas o DEPS fixa {expected_revision}."
            )
        print(f"[OK] {name}: {actual_revision}")

    print()
    print("Dependências nativas do shaderc preparadas e verificadas.")
    print("Próximo passo: ./gradlew -Pdroidsx2.useArmsx2Core=true :app:assembleDebug")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, subprocess.CalledProcessError, RuntimeError) as error:
        print(f"ERRO: {error}", file=sys.stderr)
        raise SystemExit(1)
