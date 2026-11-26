FROM devkitpro/devkita64:latest

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates curl git wget unzip xz-utils zstd \
    build-essential cmake ninja-build pkg-config ccache \
    clang lld \
    glslang-tools \
    python3 python3-dev python3-pip python3-xxhash python3-pil python3-yaml \
    libx11-xcb-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev \
    libxfixes-dev libxi-dev libxss-dev libxtst-dev libwayland-dev libxkbcommon-dev \
    libvulkan-dev libasound2-dev libpulse-dev \
    && rm -rf /var/lib/apt/lists/*

# Ensure switch-dev (libnx, libdeko3d, elf2nro, nacptool) is installed
RUN . /etc/profile.d/devkit-env.sh || true; \
    if [ ! -e "$DEVKITPRO/libnx/lib/libnx.a" ] || [ ! -e "$DEVKITPRO/libnx/lib/libdeko3d.a" ]; then \
      dkp-pacman -Sy --needed --noconfirm switch-dev; \
    fi

# Install GitHub CLI (gh) for downloading private release assets (xex-assets) if needed
RUN curl -fsSL https://cli.github.com/packages/githubcli-archive-keyring.gpg \
      | dd of=/usr/share/keyrings/githubcli-archive-keyring.gpg && \
    chmod go+r /usr/share/keyrings/githubcli-archive-keyring.gpg && \
    echo "deb [arch=$(dpkg --print-architecture) signed-by=/usr/share/keyrings/githubcli-archive-keyring.gpg] https://cli.github.com/packages stable main" \
      > /etc/apt/sources.list.d/github-cli.list && \
    apt-get update && apt-get install -y --no-install-recommends gh && \
    rm -rf /var/lib/apt/lists/*
