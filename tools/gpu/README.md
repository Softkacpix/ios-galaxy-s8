# GPU (Mali-G71 / Bifrost) bring-up artifacts

The kernel side of the S8 GPU is in place (`bsd/dev/s8_gpu.c`,
`iokit/Kernel/arm/S8GPU.cpp`). This directory holds the userspace half that
can be built away from macOS: a Bifrost shader compiler and one compiled
shader.

## What is here

- `bifrost_blob.c`: a small program that builds a fragment shader with NIR and
  compiles it with Mesa's panfrost compiler for arch 6 (Bifrost, Mali-G71,
  product 0x60). The shader writes one constant colour to render target 0.
  Copied from a Mesa 24.1.7 tree (`src/panfrost/compiler/`).
- `s8gpu_clear_shader.bin`: the compiled shader, 192 bytes, G71 quirks
  (no fp32 transcendentals, limited CLPER). `bifrost-clear-rgb.h` is the same
  data as a C array for the kernel.
- `v6-genxml.xml`: Mesa's Bifrost (v6) struct definitions, the reference for
  the job stream: `Job Header`, `Draw`, `Render Target`, `Tiler Context`,
  `Tiler Heap`, `Fragment Job Payload`.

## How the shader was produced (Linux, no SDK needed)

```
git clone --depth 1 --branch mesa-24.1.7 https://gitlab.freedesktop.org/mesa/mesa.git
python3 -m venv venv && venv/bin/pip install mako pyyaml packaging meson ninja
# glibc C11 threads clash with Mesa's copy: use glibc's
#   meson.build: after cc.has_function('thrd_create', ...)
#   add  pre_args += '-DHAVE_THRD_CREATE' ; with_c11_threads = true
# drop the standalone tool in src/panfrost/compiler/ (see bifrost_blob.c)
meson setup build mesa -Dgallium-drivers=panfrost -Dvulkan-drivers= -Dplatforms= \
  -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dopengl=false -Dllvm=disabled \
  -Dshader-cache=disabled -Dxmlconfig=disabled -Dzstd=disabled -Dbuild-tests=false \
  -Dtools= -Dvideo-codecs=
ninja -C build src/panfrost/compiler/bifrost_blob
build/src/panfrost/compiler/bifrost_blob 0.0 0.6 0.2 > s8gpu_clear_shader.bin
```

## What is still missing for the GPU to draw

One job chain that runs this shader, built by hand from `v6-genxml.xml`:

1. WRITE_VALUE job: the tiler heap start pointer (already proven on the phone
   in `s8_gpu.c`, which wrote 0xCAFEBABE from the GPU).
2. TILER job: `Tiler Context` (bounded heap, hierarchy mask, render target
   size) plus a polygon list with one full-screen triangle, and a
   `Tiler Heap` init descriptor.
3. FRAGMENT job: `Fragment Job Payload` (`Boundary`, `Start`, `End`) whose
   `Boundary` points at a state descriptor with a `Draw` (shader pointer,
   framebuffer pointer, viewport), a `Render Target` and a `Framebuffer
   Parameters` block for the destination (panel memory or a test buffer).

When that chain writes the panel memory, the GPU draws the screen. The same
`Draw` with a texture descriptor is the layer copy that would replace the CPU
`memcpy` in `SweetFramebuffer.cpp`.
