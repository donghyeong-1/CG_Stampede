# -*- coding: utf-8 -*-
"""e-class 제출용 압축 파일을 만든다(과제 안내서: 보고서, 발표자료, 프로젝트 파일, Release 실행 파일).

쓰는 법 (저장소 폴더에서, Release 빌드를 마친 뒤):
    python tools/make_submission.py              # 보고서·발표자료까지 한 묶음
    python tools/make_submission.py --game-only  # 게임만(소스·리소스·솔루션·실행 파일). 문서는 따로 낼 때

결과: build/submit/STAMPEDE_제출.zip
넣는 것: 솔루션·프로젝트 파일, src, shaders, assets, third_party, tools, README와 설명 문서,
         docs/report의 보고서·발표자료, 실행파일/(Release 실행 파일과 리소스, Visual C++ 런타임 DLL)
빼는 것: .git, build, bin의 중간 파일, 확인용 그림(docs/visual, docs/ui 등), 받은 원본 소리·그림(source),
         API 키(.env), 사용자의 저장 파일(save.txt)
"""
import glob
import os
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "build", "submit", "STAMPEDE_제출.zip")
TOP = "STAMPEDE"

ROOT_FILES = ["Stampede.sln", "Stampede.vcxproj", "Stampede.vcxproj.filters", "StampedeSettings.props", "README.md", "AGENTS.md"]
FOLDERS = ["src", "shaders", "assets", "third_party", "tools"]
DOC_FILES = ["docs/COURSE_MAP.md", "docs/IMPLEMENTATION_NOTES.md", "docs/AI_LOG.md"]
REPORT_PATTERNS = ["docs/report/*.docx", "docs/report/*.pptx", "docs/report/*.pdf"]
SKIP_PARTS = {"__pycache__", "source", ".vs"}  # source: 생성 도구에서 받은 원본
RUNTIME_DLLS = ["msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll"]


def add_folder(archive, folder, target):
    count = 0
    for base, dirs, files in os.walk(os.path.join(ROOT, folder)):
        dirs[:] = [d for d in dirs if d not in SKIP_PARTS]
        for name in files:
            full = os.path.join(base, name)
            relative = os.path.relpath(full, os.path.join(ROOT, folder)).replace("\\", "/")
            archive.write(full, "%s/%s/%s" % (TOP, target, relative))
            count += 1
    return count


def find_runtime_dlls():
    """Visual Studio의 재배포 폴더에서 런타임 DLL을 찾는다(없으면 빈 목록)."""
    found = []
    for name in RUNTIME_DLLS:
        hits = glob.glob(r"C:\Program Files\Microsoft Visual Studio\*\*\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT\%s" % name)
        if hits:
            found.append(sorted(hits)[-1])
    return found


def game_readme():
    """게임만 담는 묶음용 README: 묶음에 없는 폴더(docs, tools)와 개발 문서를 가리키는 줄을 뺀다."""
    out = []
    with open(os.path.join(ROOT, "README.md"), encoding="utf-8") as file:
        for line in file.read().splitlines():
            if line.startswith("| `docs`"):
                continue
            line = line.replace(" 자세한 목록은 `AGENTS.md`.", "")
            line = line.replace("(`tools/make_sfx_elevenlabs.py`, `tools/make_music_elevenlabs.py`)", "")
            line = line.replace("스크립트로 그렸다(`tools/`).", "스크립트로 그렸다.")
            if line.startswith("- 코드 작성에 AI 에이전트"):
                line = "- AI 활용 내역은 최종 보고서에 적었다."
            out.append(line)
    return os.linesep.join(out) + os.linesep


def main():
    game_only = "--game-only" in sys.argv
    out = os.path.join(ROOT, "build", "submit", "STAMPEDE_게임.zip") if game_only else OUT
    release = os.path.join(ROOT, "bin", "Release")
    if not os.path.isfile(os.path.join(release, "Stampede.exe")):
        print("bin/Release/Stampede.exe가 없다. 먼저 Release로 빌드한다.")
        return 1
    os.makedirs(os.path.dirname(out), exist_ok=True)
    if os.path.isfile(out):
        os.remove(out)
    # 게임만: 빌드와 실행에 필요한 것만 넣는다(개발 문서, 에셋 생성 도구, 보고서·발표자료는 뺀다).
    root_files = ["Stampede.sln", "Stampede.vcxproj", "Stampede.vcxproj.filters", "StampedeSettings.props", "README.md"] if game_only else ROOT_FILES + DOC_FILES
    folders = ["src", "shaders", "assets", "third_party"] if game_only else FOLDERS
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name in root_files:
            full = os.path.join(ROOT, name)
            if game_only and name == "README.md":
                archive.writestr("%s/README.md" % TOP, game_readme())
            elif os.path.isfile(full):
                archive.write(full, "%s/%s" % (TOP, name))
        for folder in folders:
            print("  %-12s %d개" % (folder, add_folder(archive, folder, folder)))
        reports = 0
        for pattern in ([] if game_only else REPORT_PATTERNS):
            for full in glob.glob(os.path.join(ROOT, pattern)):
                archive.write(full, "%s/%s" % (TOP, os.path.basename(full)))
                reports += 1
        print("  보고서·발표자료 %d개" % reports)
        # 실행 파일: 실행에 필요한 것만(중간 파일과 저장 파일은 뺀다).
        archive.write(os.path.join(release, "Stampede.exe"), "%s/실행파일/Stampede.exe" % TOP)
        archive.write(os.path.join(release, "glew32.dll"), "%s/실행파일/glew32.dll" % TOP)
        # 리소스는 실행 폴더가 아니라 저장소의 원본에서 넣는다(실행 폴더에는 예전 빌드가 남긴 안 쓰는 파일이 있을 수 있다).
        for sub in ("assets", "shaders"):
            for base, dirs, files in os.walk(os.path.join(ROOT, sub)):
                dirs[:] = [d for d in dirs if d not in SKIP_PARTS]
                for name in files:
                    full = os.path.join(base, name)
                    archive.write(full, "%s/실행파일/%s" % (TOP, os.path.relpath(full, ROOT).replace("\\", "/")))
        dlls = find_runtime_dlls()
        for full in dlls:
            archive.write(full, "%s/실행파일/%s" % (TOP, os.path.basename(full)))
        print("  런타임 DLL %d개%s" % (len(dlls), "" if len(dlls) == len(RUNTIME_DLLS) else " (일부를 찾지 못했다)"))
    with zipfile.ZipFile(out) as archive:
        names = archive.namelist()
        leaked = [n for n in names if os.path.basename(n) in (".env", "save.txt") or n.endswith((".pdb", ".ilk"))]
    print("저장: %s (%.1f MB, 파일 %d개)" % (out, os.path.getsize(out) / 1048576.0, len(names)))
    if leaked:
        print("들어가면 안 되는 파일:", leaked)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
