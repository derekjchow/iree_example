FROM mcr.microsoft.com/devcontainers/base:ubuntu-22.04

# Install system dependencies.
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    curl \
    git \
    wget \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

# Install Bazelisk (manages Bazel versions automatically via .bazelversion).
RUN wget -qO /usr/local/bin/bazel \
    "https://github.com/bazelbuild/bazelisk/releases/download/v1.25.0/bazelisk-linux-amd64" \
    && chmod +x /usr/local/bin/bazel

# Install uv (fast Python package manager).
RUN curl -LsSf https://astral.sh/uv/install.sh | sh \
    && ln -s /root/.local/bin/uv /usr/local/bin/uv
