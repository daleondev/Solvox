FROM ubuntu:24.04@sha256:168a88cc61bdd95c8f871e3903d4e0a525e340c2b28a70dadd6d1503ecc7c391

ARG DEBIAN_FRONTEND=noninteractive
ARG USERNAME=ubuntu
ARG LLVM_PACKAGE_VERSION=1:19.1.1-1ubuntu1~24.04.2
ARG LLVM_VERSION=19.1.1

RUN apt-get update \
    && apt-get install --yes --no-install-recommends \
        binutils-arm-none-eabi \
        ca-certificates \
        cmake \
        gcc-11 \
        gcc-arm-none-eabi \
        g++-11 \
        git \
        libgmock-dev \
        libgtest-dev \
        libnewlib-arm-none-eabi \
        libstdc++-arm-none-eabi-newlib \
        ninja-build \
        pkg-config \
        python3 \
        python3-pip \
        sudo \
        clang-19="${LLVM_PACKAGE_VERSION}" \
        clang-format-19="${LLVM_PACKAGE_VERSION}" \
        clang-tidy-19="${LLVM_PACKAGE_VERSION}" \
        libclang-19-dev="${LLVM_PACKAGE_VERSION}" \
        libclang-cpp19-dev="${LLVM_PACKAGE_VERSION}" \
        llvm-19-dev="${LLVM_PACKAGE_VERSION}" \
    && python3 -m pip install \
        --break-system-packages \
        --no-cache-dir \
        cmakelang==0.6.13 \
    && for tool in clang-format clang-tidy run-clang-tidy; do \
        update-alternatives --install \
            "/usr/bin/${tool}" \
            "${tool}" \
            "/usr/lib/llvm-19/bin/${tool}" \
            100; \
    done \
    && update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-11 100 \
    && update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-11 100 \
    && usermod --append --groups sudo "${USERNAME}" \
    && echo "${USERNAME} ALL=(ALL) NOPASSWD:ALL" > "/etc/sudoers.d/${USERNAME}" \
    && chmod 0440 "/etc/sudoers.d/${USERNAME}" \
    && git config --system --add safe.directory '*' \
    && rm -rf /var/lib/apt/lists/*

ENV CC=gcc-11
ENV CXX=g++-11
ENV ARM_NONE_EABI_SYSROOT=/usr/lib/arm-none-eabi
ENV CLANG_TOOLCHAIN_BIN_DIR=/usr/lib/llvm-19/bin
ENV PATH="/usr/lib/llvm-19/bin:${PATH}"

WORKDIR /workspaces/Solvox

RUN /bin/bash -eu -o pipefail -c '\
    llvm_version="$(llvm-config --version)"; \
    tidy_version="$(clang-tidy --version | sed -n "s/.*LLVM version \([0-9][0-9.]*\).*/\1/p")"; \
    format_version="$(clang-format --version | sed -n "s/.*version \([0-9][0-9.]*\).*/\1/p")"; \
    test "${llvm_version}" = "${LLVM_VERSION}"; \
    test "${tidy_version}" = "${LLVM_VERSION}"; \
    test "${format_version}" = "${LLVM_VERSION}"; \
    test -x /usr/lib/llvm-19/bin/run-clang-tidy; \
    if dpkg -l | awk '\''$1 == "ii" && $2 ~ /(qt6-|libqt6|cuda)/ { print; found = 1 } END { exit !found }'\''; then \
        echo "Forbidden Qt 6 or CUDA package installed" >&2; \
        exit 1; \
    fi; \
    if command -v qmake >/dev/null 2>&1 || command -v qmake6 >/dev/null 2>&1; then \
        echo "Forbidden qmake executable found" >&2; \
        exit 1; \
    fi'

