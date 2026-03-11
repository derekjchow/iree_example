# IREE MobileNet Example

Demonstrates running MobileNet v2 inference using the IREE C++ runtime API
with the Bazel build system.

## Prerequisites

- Bazel 7.4+ (or [Bazelisk](https://github.com/bazelbuild/bazelisk))
- [uv](https://docs.astral.sh/uv/) (for Python environment management)
- Linux x86_64

Or use the included **devcontainer** which has everything pre-configured.

## Quick start

### 1. Clone with submodules

```bash
git clone --recurse-submodules <repo-url>
```

If you already cloned without submodules:

```bash
git submodule update --init --recursive
```

### 2. Compile the MobileNet model

```bash
./model/compile_model.sh
```

This automatically creates a Python venv, installs the IREE compiler tools,
downloads MobileNet v2 (TFLite), converts it to MLIR, and compiles it to a
`.vmfb` file targeting the CPU.

### 3. Build the inference binary

```bash
bazel build //src:mobilenet_inference
```

### 4. Run inference

```bash
bazel-bin/src/mobilenet_inference model/mobilenet_v2_cpu.vmfb
```

## Retargeting to embedded

The device creation logic is isolated in `create_device()` in `src/main.cc`.
To target an embedded platform:

1. Replace the `local-task` driver with `local-sync` (single-threaded, no OS
   thread dependencies).
2. Use `iree-compile` with the appropriate target triple, e.g.:
   ```bash
   ./model/compile_model.sh --iree-llvmcpu-target-triple=armv7a-none-eabi
   ```
3. Update the Bazel `deps` to use the sync driver instead of the task driver.

## Project structure

```
├── .devcontainer/       # VS Code devcontainer configuration
├── model/
│   └── compile_model.sh # Downloads and compiles MobileNet v2
├── src/
│   ├── BUILD            # Bazel build target
│   └── main.cc          # Inference entry point
├── third_party/
│   └── iree/            # IREE runtime (git submodule, v3.1.0)
├── WORKSPACE            # Bazel workspace with IREE dependency
├── .bazelrc             # Bazel build flags
└── .bazelversion        # Pinned Bazel version
```
