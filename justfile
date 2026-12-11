set shell := ["cmd.exe", "/c"]

MSVC := "E:\\visualstudio\\Community\\VC\\Auxiliary\\Build\\vcvarsall.bat"

_setup:
  if not exist build mkdir build

_cleanup:
  del /Q build\ReflexBoost.obj
  del /Q build\MemoryModuleNoWarning.obj

build: _setup
  call {{ MSVC }} x64 && \
    rc /nologo /fo build\_resource.res resource.rc && \
    cl /std:c++17 /nologo /O2 /MT /LD /W3 /EHsc /Fo"build\\" \
      ReflexBoost.c MemoryModuleNoWarning.c build\_resource.res \
      /link /DYNAMICBASE /NXCOMPAT /OUT:"build\ReflexBoost.asi"
  just _cleanup

_inspect:
  call {{ MSVC }} x64 && \
    dumpbin /exports MinHook.x64.dll
