# SPDX-License-Identifier: GPL-3.0-or-later
ARG BASE_IMAGE=debian:13-slim
FROM ${BASE_IMAGE}
ARG INSTALL_DEPS=ON

RUN if [ "${INSTALL_DEPS}" = ON ]; then apt-get update && apt-get install -y --no-install-recommends \
    build-essential ca-certificates cmake desktop-file-utils dpkg-dev file \
    libkirigami-dev libxkbcommon-dev libzim-dev ninja-build openssl pkg-config \
    python3 python3-websocket qt6-declarative-dev qt6-webengine-dev \
    qml6-module-org-kde-kirigami qml6-module-qtqml-workerscript qml6-module-qtquick \
    qml6-module-qtquick-controls qml6-module-qtquick-dialogs qml6-module-qtquick-layouts \
    qml6-module-qtquick-window qml6-module-qtwebengine xauth xdotool xvfb zim-tools \
    && rm -rf /var/lib/apt/lists/*; fi

WORKDIR /opt/zimshelf
COPY CMakeLists.txt LICENSE ./
COPY assets assets
COPY examples examples
COPY packaging packaging
COPY qml qml
COPY src src
COPY tests tests
ARG COVERAGE=ON
RUN cmake -S . -B /opt/zimshelf-build -G Ninja \
      -DZIMSHELF_BUILD_TESTS=ON -DZIMSHELF_COVERAGE=${COVERAGE} \
    && cmake --build /opt/zimshelf-build --parallel 2

CMD ["ctest", "--test-dir", "/opt/zimshelf-build", "--output-on-failure"]
