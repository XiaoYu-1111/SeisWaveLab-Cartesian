"""Create portable and source ZIPs from a clean checkout and the outer Windows build."""
from pathlib import Path
from urllib.parse import quote, unquote
import hashlib
import json
import re
import shutil
import subprocess
import tempfile
import zipfile

from check_repository import ROOT, check, git

OUT = ROOT.parent / "out"
BIN = OUT / "bin/RelWithDebInfo"
PRODUCT = "SeisWaveLab_Cartesian"
URL = "https://github.com/XiaoYu-1111/SeisWaveLab-Cartesian"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def put(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def copy(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dst)


def archive(folder, output, info):
    put(folder/"BUILD_INFO.json", json.dumps(info, indent=2) + "\n")
    files = sorted(p for p in folder.rglob("*") if p.is_file())
    manifest = {p.relative_to(folder).as_posix(): sha(p) for p in files}
    index = folder/"FILE_MANIFEST.json"
    put(index, json.dumps(manifest, ensure_ascii=False, indent=2) + "\n")
    path = output/(folder.name + ".zip")
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=5) as z:
        for p in files + [index]:
            z.write(p, p.relative_to(folder.parent).as_posix())
    with zipfile.ZipFile(path) as z:
        for name, expected in manifest.items():
            if hashlib.sha256(z.read(folder.name + "/" + name)).hexdigest() != expected:
                raise ValueError("ZIP mismatch: " + name)
        if z.read(folder.name + "/" + index.name) != index.read_bytes():
            raise ValueError("Manifest mismatch")
    return path


def bundle_sdk(source, cache):
    presets = []
    for key, subdir, lib in (("GLM", "glm", ""), ("GLEW", "include", "lib/Release/x64/glew32s.lib"),
                             ("GLFW", "include", "lib-vc2022/glfw3.lib")):
        var = f"SEISWAVE_{key}_ROOT"
        origin = Path(cache[var])
        rel = "third_party/sdk/" + key.lower()
        for p in (origin/subdir).rglob("*"):
            if p.is_file() and p.suffix.lower() in {".h", ".hpp", ".inl", ".cpp", ".cuh", ".ixx"}:
                copy(p, source/rel/p.relative_to(origin))
        if lib:
            copy(origin/lib, source/rel/lib)
        presets.append(f'set({var} "${{CMAKE_CURRENT_LIST_DIR}}/{rel}" CACHE PATH "Bundled {key}")')
    presets.append('set(CMAKE_CUDA_ARCHITECTURES "' + cache["CMAKE_CUDA_ARCHITECTURES"] + '" CACHE STRING "CUDA targets")')
    put(source/"bundled-deps.cmake", "\n".join(presets) + "\n")
    put(source/"01_重新构建.md", """# 从源码构建

在短路径解压，使用 VS 2022 x64 开发者终端。需安装 CMake 3.26+、Ninja、Windows SDK 和 CUDA Toolkit 12.8。
在本文件同级目录执行下列命令。随附图形库的许可见 third_party/licenses。

    cmake -S . -B ../out/build/standalone/Release -G Ninja -C bundled-deps.cmake -DCMAKE_BUILD_TYPE=Release
    cmake --build ../out/build/standalone/Release --target SeisWaveLab --parallel 4
    ../out/bin/Release/SeisWaveLab_Cartesian.exe --version

[构建和验证](docs/05_构建与发布/03_构建指南.md)
""")


def portable_docs(portable, tracked, commit):
    for name in tracked:
        if name.startswith("docs/tools/"):
            continue
        if not (name.startswith("docs/") or name in ("VERSION", "LICENSE", "第三方许可说明.md", "更新日志.md",
                "README.md", "英文说明.md", "贡献指南.md", "resources/icons/SeisWaveLab.png")):
            continue
        copy(ROOT/name, portable/name)
    for page in portable.rglob("*.md"):
        def link(match):
            ref = match[1]
            if ref.startswith(("https:", "http:", "mailto:", "#")):
                return match[0]
            path, mark, anchor = ref.partition("#")
            p = (page.parent/unquote(path)).resolve()
            if p.exists():
                return match[0]
            rel = p.relative_to(portable)
            kind = "tree" if (ROOT/rel).is_dir() else "blob"
            return f"]({URL}/{kind}/{commit}/{quote(rel.as_posix())}{mark}{anchor})"
        body = page.read_text(encoding="utf-8")
        put(page, re.sub(r"\]\(([^)\n]+)\)", link, body))


def main():
    version, tracked = check()
    if git("status", "--porcelain").strip():
        raise SystemExit("Commit the intended release files first.")
    commit = git("rev-parse", "HEAD").strip()
    exe = BIN/(PRODUCT + ".exe")
    label = subprocess.check_output([str(exe), "--version"], text=True).strip()
    if label != "SeisWave Lab Cartesian v" + version:
        raise ValueError("Rebuild the application for VERSION")
    data = (OUT/"build/x64-Release/CMakeCache.txt").read_text(encoding="utf-8")
    cache = dict(re.findall(r"^(\w+):\w+=(.*)$", data, re.M))
    cuda = Path(cache["CMAKE_CUDA_COMPILER"]).parents[1]
    info = dict(version=version, commit=commit, repository=URL, configuration=cache["CMAKE_BUILD_TYPE"],
                cuda_architectures=cache["CMAKE_CUDA_ARCHITECTURES"], application_sha256=sha(exe))
    base = PRODUCT + "-v" + version
    dest = OUT/"releases"/("v" + version)
    if dest.exists():
        raise SystemExit("Release directory exists. Preserve the previous output before repackaging.")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT, prefix="pkg-") as tmp:
        stage = Path(tmp)
        output = stage/"deliverables"
        output.mkdir()
        portable = stage/(base + "-Windows-x64-Portable")
        source = stage/(base + "-Source")
        for name in tracked:
            copy(ROOT/name, source/name)
        bundle_sdk(source, cache)
        portable_docs(portable, tracked, commit)
        copy(exe, portable/exe.name)
        for dll in ["cudart64_12", "concrt140", "vcomp140", "vcruntime140", "vcruntime140_1",
                    "msvcp140", "msvcp140_1", "msvcp140_2", "msvcp140_atomic_wait", "msvcp140_codecvt_ids"]:
            copy(BIN/(dll+".dll"), portable/(dll+".dll"))
        for name in tracked:
            if name.startswith("shaders/"):
                subdir = "resource_CUDA_V1/shader" if name.startswith("shaders/two_d/") else "resource_Seis3D"
                rel = Path(subdir)/Path(name).name
                if sha(ROOT/name) != sha(BIN/rel):
                    raise ValueError("Rebuild shader: " + name)
                copy(BIN/rel, portable/rel)
        copy(ROOT/"resources/icons/SeisWaveLab.png", portable/"resource_CUDA_V1/images/icon_Seis.png")
        shutil.copytree(ROOT/"third_party/licenses", portable/"licenses")
        for lib in ("imgui", "implot"):
            copy(ROOT/"third_party"/lib/"LICENSE.txt", portable/"licenses"/(lib+"_LICENSE.txt"))
        copy(cuda/"EULA.txt", portable/"licenses/NVIDIA_CUDA_EULA.txt")
        put(portable/"01_使用说明.md", f"""# {label}

完整解压到可写目录，双击 {exe.name}。保留同级 DLL 和资源目录。程序需要 OpenGL 4.3 和系统中文字体，CPU 模式无需另装 CUDA Toolkit。更新时先备份设置与模拟数据。

[快速上手](docs/01_入门与操作/01_快速上手.md) · [文档导航](docs/README.md) · [版本记录](更新日志.md)
""")
        archives = [archive(folder, output, info) for folder in (portable, source)]
        put(output/"SHA256SUMS.txt", "".join(f"{sha(p)}  {p.name}\n" for p in archives))
        put(output/"发布说明.md", f"""# SeisWave Lab · Cartesian v{version}

[源代码]({URL}/tree/v{version}) · [提交 {commit[:7]}]({URL}/commit/{commit})

直角坐标项目统一采用系列正式版编号，保留原有 v2.0.0-beta.1 预发布记录。

## 下载与运行

- Windows-x64-Portable.zip 适用于 Windows x64。完整解压到可写目录，启动 SeisWaveLab_Cartesian.exe。需要支持 OpenGL 4.3 的驱动。可选择 CPU/OpenMP，CUDA 加速需要兼容的 NVIDIA 驱动。
- Source.zip 包含源码、示例、测试、中文文档及 GLFW、GLEW、GLM 构建依赖。重建步骤见包内 01_重新构建.md。
- SHA256SUMS.txt 列出两个 ZIP 的 SHA-256，可用 PowerShell 的 Get-FileHash 核对。

## 本版内容

- 二维三层介质、地表震源和 100 道实时记录。按空格启动，支持连续激发和波场对照。
- 三维体视图、正交剖面、三分量记录和异步 VTI 模型导入。提供计算步距和等时间间隔采集。
- 12 种系列主题。中文说明按六类整理，源码按共享、二维、三维模块组织。

[运行指南]({URL}/blob/v{version}/docs/README.md) · [本版验证]({URL}/blob/v{version}/docs/04_验证与实验/09_发布验证.md)
""")
        # Inherit normal release directory permissions rather than a private temp ACL.
        shutil.copytree(output, dest, copy_function=shutil.copyfile)
    print(dest)


if __name__ == "__main__":
    main()
