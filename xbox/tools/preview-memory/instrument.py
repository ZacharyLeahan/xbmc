"""Apply Games wall measurement hooks to a disposable, prepared XODK build tree."""
import argparse
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("stage", type=Path, help="private copy of the prepared Kodi source")
parser.add_argument("xodk", type=Path, help="XODK source matching the installed SDK")
args = parser.parse_args()
stage = args.stage.resolve()
here = Path(__file__).resolve().parent
if (stage / ".git").exists() or not (stage / "xbmc" / "windowing" / "xbox").exists():
    parser.error("supply a disposable staged Xbox source tree")
if not (args.xodk / "src/engines/opengl/state/state.h").is_file():
    parser.error("XODK source tree lacks the OpenGL context definition")
manager = stage / "xbmc/guilib/GUIWindowManager.cpp"
window = stage / "xbmc/windowing/xbox/WinSystemXboxGL.cpp"
cmake = stage / "CMakeLists.txt"
entry = "void CGUIWindowManager::FrameMove()\n{"
register = "void CWinSystemXboxGL::Register()"
sources = {p: p.read_text() for p in (manager, window, cmake)}
if (entry not in sources[manager] or register not in sources[window]
        or "QaTextureBytes" in sources[manager] or (stage / "qa-textures.cpp").exists()):
    parser.error("unexpected source revision or instrumentation already present")

# Replace files atomically. Prepared sources may be hard-linked to a checkout.
def replace_file(path, contents):
    tmp = path.with_name(path.name + ".preview-qa")
    tmp.write_text(contents)
    tmp.replace(path)

sdk = args.xodk.resolve().as_posix()
cmake_hooks = f'''
target_sources(xbmc PRIVATE qa-textures.cpp)
set_property(SOURCE qa-textures.cpp APPEND PROPERTY COMPILE_OPTIONS -Wno-invalid-constexpr)
set_property(SOURCE qa-textures.cpp APPEND PROPERTY INCLUDE_DIRECTORIES
  "{sdk}/src" "{sdk}/third_party/cglm/include")
'''
headers = ('#include "GUIUserMessages.h"\n#include "utils/MemUtils.h"\n'
           '#include "utils/log.h"\nunsigned QaTextureBytes();\nvoid QaSnapshot(int,int);\n')
replace_file(manager, headers + sources[manager].replace(entry, entry + "\n" + (here / "route.inc").read_text(), 1))
replace_file(window, sources[window].replace(register, (here / "scanout.inc").read_text() + "\n" + register, 1))
replace_file(stage / "qa-textures.cpp", (here / "textures.cpp").read_text())
replace_file(cmake, sources[cmake] + cmake_hooks)
