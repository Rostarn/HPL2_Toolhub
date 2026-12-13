#!/usr/bin/env python3
"""Extract all Amnesia: The Dark Descent AngelScript API signatures from LuxScriptHandler.cpp."""

import os
import re

def extract_api(lux_cpp_path):
    with open(lux_cpp_path, "r", encoding="utf-8", errors="replace") as f:
        text = f.read()

    # Find AddFunc("...", ...) calls inside InitScriptFunctions
    pattern = re.compile(r'AddFunc\(\s*"([^"]+)"\s*,')
    sigs = []
    seen = set()
    for m in pattern.finditer(text):
        sig = " ".join(m.group(1).strip().split())
        if sig in seen:
            continue
        seen.add(sig)
        # Extract function name
        nm = re.search(r'([A-Za-z_][A-Za-z0-9_]*)\s*\(', sig)
        if not nm:
            continue
        name = nm.group(1)
        sigs.append((name, sig))
    return sigs

def write_header(sigs, out_path):
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    lines = [
        "/*",
        " * Auto-generated from amnesia/src/game/LuxScriptHandler.cpp",
        " * Full Amnesia: The Dark Descent AngelScript API declarations for HPL2_Toolhub Script Editor.",
        " */",
        "",
        "#ifndef HPL2_TOOLHUB_SCRIPT_API_H",
        "#define HPL2_TOOLHUB_SCRIPT_API_H",
        "",
        "struct sToolhubScriptFunc",
        "{",
        "    const char* mpName;",
        "    const char* mpDecl;",
        "};",
        "",
        f"static const int glToolhubScriptFuncCount = {len(sigs)};",
        "static const sToolhubScriptFunc gvToolhubScriptFuncs[] = {",
    ]
    for name, decl in sigs:
        decl_esc = decl.replace("\\", "\\\\").replace('"', '\\"')
        lines.append(f'    {{ "{name}", "{decl_esc}" }},')
    lines.append("};")
    lines.append("")
    lines.append("#endif // HPL2_TOOLHUB_SCRIPT_API_H")
    lines.append("")

    with open(out_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    print(f"Generated {out_path} with {len(sigs)} Amnesia AngelScript functions.")

def main():
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    lux_cpp = os.path.join(repo_root, "amnesia", "src", "game", "LuxScriptHandler.cpp")
    out_h = os.path.join(repo_root, "HPL2", "tools", "editors", "toolhub", "ToolhubScriptAPI.h")
    sigs = extract_api(lux_cpp)
    write_header(sigs, out_h)

if __name__ == "__main__":
    main()
