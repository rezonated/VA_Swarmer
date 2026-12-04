# Starter Project (Mobile)

A Blueprint-only Unreal Engine 5.9 project based on [daftsoftware/StarterProject](https://github.com/daftsoftware/StarterProject). It targets Windows and Wasm (WebGPU in the browser).

## Changes from the original

- **Third Person template content** added to `Content/` (Mannequin, ThirdPersonBP, etc.)
- **`StarterHotpatch` module** (C++) replaced with the pluginized version from [Vaei/ForwardRender](https://github.com/Vaei/ForwardRender), included as a git submodule at `Plugins/ForwardRender`
- **ProjectCleaner** plugin removed
- **All project C++ modules removed**. This is now a Blueprint-only project
- **Wasm** added to the target platforms

## Getting Started

1. Clone with submodules:
   ```
   git clone --recurse-submodules <repo-url>
   ```
2. Open `VA_Base.uproject` in Unreal Engine 5.9
3. The ForwardRender plugin will auto-compile on first editor launch

## Wasm

UE 5.9 packages Wasm with emscripten 6.0.10 only. Set `WASM_EMSDK_ROOT` and `EMSDK` to the emscripten 6.0.10 folder before packaging.
