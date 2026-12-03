# Bundled Windows x64 dependencies
- GLFW 3.4: official glfw-3.4.bin.WIN64.zip, lib-vc2022/glfw3.lib (/MD static GLFW).
  https://www.glfw.org/download
- GLEW 2.2.0: official glew-2.2.0-win32.zip, x64 import library and matching DLL.
  https://github.com/nigels-com/glew/releases/tag/glew-2.2.0
- GLM 1.0.3 headers: copied from the existing local GLM installation; no binary library needed.
  https://github.com/g-truc/glm
- Copyright notices and redistribution terms: licenses/ and notices inside each header.
- OpenGL32, User32, Gdi32 and Shell32 come from the standard Windows SDK (not redistributed).
- Visual C++ /MD runtime must be installed. Visual Studio C++ workload installs it; an EXE-only recipient may need the Microsoft Visual C++ 2015-2022 x64 Redistributable.
- stb_image.h: single-header image loader (public domain / MIT), copied from the course practice bundle (실습3-9/third_party/include).
  https://github.com/nothings/stb
- Jua (배민 주아) 글꼴: assets/fonts/Jua-Regular.ttf, SIL Open Font License 1.1 (assets/fonts/OFL.txt). 게임이 AddFontResourceExW(FR_PRIVATE)로 실행 중에만 올려 UI 글자에 쓴다.
