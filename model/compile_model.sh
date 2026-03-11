#!/bin/bash
# Downloads MobileNet v2 (TFLite) and compiles it to an IREE VMFB module.
#
# Automatically creates a venv and installs IREE compiler tools if needed.
#
# Usage:
#   ./model/compile_model.sh [extra iree-compile flags...]
#
# The default target is x86_64 (host).  For embedded ARM targets, pass e.g.:
#   ./model/compile_model.sh --iree-llvmcpu-target-triple=armv7a-none-eabi

set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
MODEL_DIR="${SCRIPT_DIR}"
VENV_DIR="${PROJECT_ROOT}/.venv"

# Pinned versions — TF 2.18 and IREE 3.1.0 are tested compatible.
TENSORFLOW_VERSION="tensorflow>=2.18,<2.19"
IREE_COMPILER_VERSION="iree-base-compiler==3.1.0"
IREE_RUNTIME_VERSION="iree-base-runtime==3.1.0"
IREE_TFLITE_VERSION="iree-tools-tflite"

# Create the venv if it doesn't exist.
if [ ! -d "${VENV_DIR}" ]; then
  echo "Creating Python venv at ${VENV_DIR}..."
  uv venv "${VENV_DIR}"
fi

# Activate the venv if not already active.
if [ -z "${VIRTUAL_ENV:-}" ]; then
  source "${VENV_DIR}/bin/activate"
fi

# Install IREE compiler tools if iree-compile is not available.
if ! command -v iree-compile &>/dev/null; then
  echo "Installing IREE compiler tools..."
  uv pip install \
    "${TENSORFLOW_VERSION}" \
    "${IREE_COMPILER_VERSION}" \
    "${IREE_RUNTIME_VERSION}" \
    "${IREE_TFLITE_VERSION}"
fi

TFLITE_URL="https://storage.googleapis.com/download.tensorflow.org/models/tflite_11_05_08/mobilenet_v2_1.0_224.tgz"
TFLITE_PATH="${MODEL_DIR}/mobilenet_v2.tflite"
MLIR_PATH="${MODEL_DIR}/mobilenet_v2.mlir"
VMFB_PATH="${MODEL_DIR}/mobilenet_v2_cpu.vmfb"

# Download and extract TFLite model if not present.
if [ ! -f "${TFLITE_PATH}" ]; then
  echo "Downloading MobileNet v2 TFLite model..."
  curl -L -o /tmp/mobilenet_v2.tgz "${TFLITE_URL}"
  tar -xzf /tmp/mobilenet_v2.tgz -C /tmp
  mv /tmp/mobilenet_v2_1.0_224.tflite "${TFLITE_PATH}"
  rm -f /tmp/mobilenet_v2.tgz
fi

# Import TFLite -> MLIR (TOSA bytecode).
if [ ! -f "${MLIR_PATH}" ]; then
  echo "Importing TFLite to MLIR..."
  iree-import-tflite "${TFLITE_PATH}" -o "${MLIR_PATH}"
fi

# Compile MLIR -> VMFB.
echo "Compiling MLIR to VMFB..."
iree-compile \
  --iree-hal-target-device=local \
  --iree-hal-local-target-device-backends=llvm-cpu \
  --iree-llvmcpu-target-cpu=host \
  "$@" \
  "${MLIR_PATH}" \
  -o "${VMFB_PATH}"

echo "Done. Output: ${VMFB_PATH}"
