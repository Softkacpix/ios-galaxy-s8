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
- `s8gpu_clear_shader.bin`: the compiled fragment shader, 192 bytes, G71 quirks
  (no fp32 transcendentals, limited CLPER). `bifrost-clear-rgb.h` is the same
  data as a C array for the kernel.
- `s8gpu_vs_shader.bin`: the compiled vertex shader, 144 bytes. It reads one
  `vec2` attribute (location 0) and writes it to `gl_Position` with z = 0,
  w = 1. Three vertices at -1,-1 / 3,-1 / -1,3 cover the screen.
  `bifrost-vs-tri.h` is the same data as a C array.

## Vertex shader notes (found the hard way)

- `gl_VertexID` does not compile for arch 6: Mesa asserts that `malloc_idvs`
  (a Valhall-only path) is set when the shader reads the vertex ID. Use an
  attribute instead.
- `bifrost_preprocess_nir` turns the `gl_Position` write into
  `load_viewport_scale` / `load_viewport_offset` intrinsics, which the full
  driver lowers to uniform loads. The tool has no uniforms, so it rewrites
  both intrinsics to scale 1 and offset 0. The shader then writes clip space
  and the hardware does the viewport transform.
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

## Descriptor values for the job chain (Mesa v6 / Bifrost)

From `v6.xml` and `pan_desc.c`, for a 64x64 RGBA8 linear render target:

- Job header word 4: `1 | (type << 1) | (1 << 16)`. Types: vertex 5, tiler 7,
  fragment 9, write value 2.
- `Invocation`: invocations - 1 in word 0; `thread_group_split = 2`
  (`MALI_SPLIT_MIN_EFFICIENT`) at bit 28 of word 1.
- `Primitive`: draw mode 8 (triangles), index type 0, first provoking vertex
  and both depth culls set, `job_task_split = 6`; index count - 1 in word 3.
- `Tiler Context`: hierarchy mask 0x4 for 64x64 (one 64x64 bin), sample
  pattern 0, fb size - 1 in word 3, heap pointer in words 6-7. Words 8..47
  (weights, state) stay 0.
- `Tiler Heap`: size at word 1, base at 2-3, bottom at 4-5, top at 6-7.
- `Framebuffer Parameters`: pre/post frame shader mode 0 (never); size - 1 in
  word 8; bounds in words 9 and 10; word 11 = tie-break 2 << 6, effective
  tile size log2 8 << 9, render target count - 1 << 19, colour buffer
  allocation (bytes >> 10) << 24; word 12 = Z internal format D24 << 16;
  tiler context pointer in words 14-15.
- `Render Target` (64 bytes after that): word 0 = internal format R8G8B8A8
  (1) << 26; word 1 = write enable 1, writeback format R8G8B8A8 (19) << 3,
  block format linear (2) << 10, dithering 1 << 15, swizzle XYZW << 16;
  frame buffer base in words 8-9, row stride in word 10.
- `Fragment Job Payload`: bounds in 16x16 tiles in words 0 and 1; framebuffer
  pointer in words 2-3.

Both `Draw` blocks in a tiler job point State at the *fragment* renderer
state; the vertex job (or an indexed vertex job) carries the vertex state.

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

## Results from the phone (patch 0139, boot arg s8gpu=5)

The job chain is written in `xnu-gpu/bsd/dev/s8_gpu.c` (`gpu_render_test`) and
the shaders are in `bsd/dev/s8_gpu_shaders.h`. Measured on the phone:

    render: AS0 status 0, descriptors 0x1004000, target 0x1005000, heap 0x1009000
    render: vertex alone irq raw 0 JS1 status 0x8 head 0x1004380 fault 0x9002c2 at 000000000
    render: fragment irq raw 0x10000 JS0 status 0x58 head 0x1004540 fault 0x9002c2 at 000000000
    render: fjob exception 0x10258
    render: target words 0x11111111 0 0 0 (was 11111111)

So the first vertex job does not dispatch: the job slot head stays at the job,
JS status is 0x8, no interrupt arrives, and the address space reports a fault
at address 0. The old write-value job in the same slot still works, so the bus
and the page tables are fine. Facts to keep:

- `exception_status == 0x1` in a job header means "complete" (see
  `decode_jm.c: pandecode_abort_on_fault`). 0 or 0x10258 means it did not run
  or it stopped with an error.
- A slot that faults stays stopped. Every later test in the same boot reports
  the first fault and the first head, so each test must reset the GPU
  (`gpu_power_up`) and reinstall the address space first.
- Slot 1 affinity `0x17771777` already contains the tiler bit, so affinity is
  not the reason the tiler job does not start.
