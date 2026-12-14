FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive \
    CLANG_BIN=/usr/bin \
    CCACHE_DIR=/workspace/ccache \
    CCACHE_MAXSIZE=10G \
    CCACHE_COMPRESS=1

RUN apt-get -o Acquire::Retries=3 -o Acquire::http::Pipeline-Depth=0 update && apt-get install -y --no-install-recommends \
    bc \
    bison \
    ca-certificates \
    ccache \
    clang \
    cpio \
    curl \
    flex \
    git \
    libelf-dev \
    libssl-dev \
    lld \
    llvm \
    lz4 \
    make \
    python3 \
    rsync \
    xz-utils \
    zip \
    && rm -rf /var/lib/apt/lists/* \
    && mkdir -p /usr/local/ccache-clang \
    && ln -sf /usr/bin/ccache /usr/local/ccache-clang/clang \
    && clang --version | head -n 1 \
    && ld.lld --version | head -n 1

WORKDIR /workspace
