workspace(name = "iree_example")

load("@bazel_tools//tools/build_defs/repo:http.bzl", "http_archive")

###############################################################################
# Skylib (required before IREE workspace setup)
###############################################################################
http_archive(
    name = "bazel_skylib",
    sha256 = "bc283cdfcd526a52c3201279cda4bc298652efa898b10b4db0837dc51652756f",
    urls = [
        "https://mirror.bazel.build/github.com/bazelbuild/bazel-skylib/releases/download/1.7.1/bazel-skylib-1.7.1.tar.gz",
        "https://github.com/bazelbuild/bazel-skylib/releases/download/1.7.1/bazel-skylib-1.7.1.tar.gz",
    ],
)

###############################################################################
# IREE — referenced as a local git submodule (with its own submodules).
# Run: git submodule update --init --recursive
###############################################################################
local_repository(
    name = "iree_core",
    path = "third_party/iree",
)

# LLVM's Bazel overlay from IREE's bundled LLVM submodule.
new_local_repository(
    name = "llvm-project",
    path = "third_party/iree/third_party/llvm-project/utils/bazel/llvm-project-overlay",
    build_file_content = "# Placeholder — overlay provides its own BUILD files.",
)

# LLVM raw sources (needed by some IREE tablegen rules).
new_local_repository(
    name = "llvm-raw",
    path = "third_party/iree/third_party/llvm-project",
    build_file_content = "# Placeholder — raw LLVM sources.",
)

# Load IREE's third-party submodule dependencies.
load("@iree_core//build_tools/bazel:workspace.bzl", "configure_iree_submodule_deps")
configure_iree_submodule_deps(
    iree_repo_alias = "@iree_core",
    iree_path = "third_party/iree",
)
