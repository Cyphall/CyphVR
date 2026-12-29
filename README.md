[![Build](https://github.com/Cyphall/CyphVR/actions/workflows/build.yaml/badge.svg)](https://github.com/Cyphall/CyphVR/actions/workflows/build.yaml)

# CyphVR

An experimental VR addon for [CyphGPU](https://github.com/Cyphall/CyphGPU).

## Build

CyphVR supports Windows and Linux.

### Requirements:

- MSVC, Clang or GCC
- CMake 3.28+
- Ninja
- VCPKG_ROOT env variable set to a vcpkg install, or another way of providing dependencies

> [!NOTE]  
> All CMake presets require vcpkg.
>
> When building the sample app, Linux may need some additional system dependencies.

### Steps:

```bash
cmake --preset [PRESET_NAME]
cmake --build --preset [PRESET_NAME] --target CyphVR # or CyphVR_sample
```
