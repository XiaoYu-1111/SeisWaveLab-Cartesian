"""Check layout, tracked local links and release metadata without building."""
from pathlib import Path
from urllib.parse import unquote
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def git(*args):
    return subprocess.check_output(
        ["git", "-c", "safe.directory=" + ROOT.as_posix(), "-C", str(ROOT), *args]
    ).decode("utf-8")


def check():
    version = (ROOT / "VERSION").read_text(encoding="ascii").strip()
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        raise ValueError("Invalid VERSION")
    tracked = set(git("ls-files", "-z").split("\0")) - {""}
    paths = tracked | {str(p.as_posix()) for name in tracked for p in Path(name).parents}
    errors = []
    for item in ("src/common", "src/two_d", "src/three_d", "include/SeisCommon",
                 "include/Seis2D", "include/Seis3D", "third_party", "VERSION"):
        if item not in paths:
            errors.append("Missing " + item)
    for name in ("README.md", "更新日志.md"):
        if "v" + version not in (ROOT/name).read_text(encoding="utf-8"):
            errors.append("Version mismatch in " + name)
    count = pages = 0
    for name in sorted(tracked):
        if name.endswith((".exe", ".dll", ".pdb", ".ttc", ".ttf", ".pyc")):
            errors.append("Unexpected binary " + name)
        if not name.endswith(".md") or name.startswith("third_party/"):
            continue
        pages += 1
        file = ROOT / name
        body = re.sub(r"~~~.*?~~~|```.*?```", "", file.read_text(encoding="utf-8"), flags=re.S)
        for ref in re.findall(r'\]\(([^)\n]+)\)|<img [^>]*src="([^"]+)"', body):
            target = (ref[0] or ref[1]).partition("#")[0]
            if not target or target.startswith(("https:", "http:", "mailto:")):
                continue
            path = (file.parent / unquote(target)).resolve()
            count += 1
            if not path.is_relative_to(ROOT) or path.relative_to(ROOT).as_posix() not in paths:
                errors.append(f"{name}: untracked or missing {target}")
    if errors:
        raise SystemExit("\n".join(errors))
    print(f"v{version}: {pages} pages, {count} tracked links, {len(tracked)} files")
    return version, sorted(tracked)


if __name__ == "__main__":
    check()
