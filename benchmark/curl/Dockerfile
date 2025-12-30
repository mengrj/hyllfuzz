FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
ENV SUBJECTS_DIR=/subjects
ENV HYLLFUZZ_DIR=/hyllfuzz

# Install dependencies
RUN apt-get update && apt-get install -y \
    build-essential \
    wget \
    curl \
    git \
    autoconf \
    libtool \
    pkg-config \
    cmake \
    zlib1g-dev \
    libssl-dev \
    libnghttp2-dev \
    libssh2-1-dev \
    libpsl-dev \
    ca-certificates \
    python3 \
    python3-pip \
    clang-12 \
    clang++-12 \
    llvm-12-dev \
    llvm-12 \
    gcovr \
    xxd \
    unzip \
    m4 \
    valgrind \
    libedit-dev \
    lcov \
    && apt-get clean

# Set up clang and LLVM
RUN ln -sf /usr/bin/clang-12 /usr/bin/clang
RUN ln -sf /usr/bin/clang++-12 /usr/bin/clang++
ENV LLVM_CONFIG=/usr/bin/llvm-config-12

# Create directories
RUN mkdir -p ${SUBJECTS_DIR}
WORKDIR ${SUBJECTS_DIR}

# Get curl and curl-fuzzer source code
RUN git clone https://github.com/curl/curl-fuzzer.git ${SUBJECTS_DIR}/curl-fuzzer
RUN git -C ${SUBJECTS_DIR}/curl-fuzzer checkout dd486c1e5910e722e43c451d4de928ac80f5967d
RUN cp -r ${SUBJECTS_DIR}/curl-fuzzer ${SUBJECTS_DIR}/curl-fuzzer-gcovr
RUN cp -r ${SUBJECTS_DIR}/curl-fuzzer ${SUBJECTS_DIR}/curl-fuzzer-afl

RUN git clone https://github.com/curl/curl.git ${SUBJECTS_DIR}/curl
WORKDIR ${SUBJECTS_DIR}/curl
RUN git checkout curl-8_13_0
RUN autoreconf -fi
RUN cp -r ${SUBJECTS_DIR}/curl ${SUBJECTS_DIR}/curl-afl
RUN cp -r ${SUBJECTS_DIR}/curl ${SUBJECTS_DIR}/curl-gcovr

# Copy hyllfuzz and compile it
ARG HYLLFUZZ_HOST_DIR
COPY ${HYLLFUZZ_HOST_DIR} /hyllfuzz
RUN cd /hyllfuzz/ && make && cd llvm_mode && make && cd .. && make install

# Build AutoBug tool
WORKDIR /hyllfuzz/agent/AutoBug
RUN git clean -d -f
RUN bash -x build.sh

# Build original curl without any instrumentation
WORKDIR ${SUBJECTS_DIR}/curl
RUN mkdir -p /curl-lib/ori
RUN export INSTALLDIR=/curl-lib/ori && \
            CC="gcc" CXX="g++" ./configure --prefix=${INSTALLDIR} \
            --disable-shared \
            --enable-debug \
            --enable-maintainer-mode \
            --disable-symbol-hiding \
            --enable-ipv6 \
            --enable-websockets \
            --without-libpsl \
            --with-openssl \
            --with-random=/dev/null && \
            make -j"$(nproc)" && \
            make install

# Build curl with gcov instrumentation
WORKDIR ${SUBJECTS_DIR}/curl-gcovr
RUN mkdir -p /curl-lib/gcovr
RUN export INSTALLDIR=/curl-lib/gcovr && \
            CC="gcc" CXX="g++" ./configure --prefix=${INSTALLDIR} \
            --disable-shared \
            --enable-debug \
            --enable-maintainer-mode \
            --disable-symbol-hiding \
            --enable-ipv6 \
            --enable-websockets \
            --without-libpsl \
            --with-openssl \
            --enable-code-coverage \
            --with-random=/dev/null && \
            make -j"$(nproc)" && \
            make install

# Build curl with AFL instrumentation
WORKDIR ${SUBJECTS_DIR}/curl-afl
RUN mkdir -p /curl-lib/afl
RUN export INSTALLDIR=/curl-lib/afl/ && \
            CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ ./configure --prefix=${INSTALLDIR} \
            --disable-shared \
            --enable-debug \
            --enable-maintainer-mode \
            --disable-symbol-hiding \
            --enable-ipv6 \
            --enable-websockets \
            --without-libpsl \
            --with-openssl \
            --with-random=/dev/null && \
            make -j"$(nproc)" && \
            make install

# Build curl-fuzzer with different instrumentations
# 1) Build AFL-instrumented curl-fuzzer
WORKDIR ${SUBJECTS_DIR}/curl-fuzzer-afl
RUN autoreconf -fi
RUN export INSTALLDIR=/curl-lib/afl/ && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ ./configure --disable-shared && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ make -j"$(nproc)" && \
    mkdir -p /curl-bins/afl && \
    cp curl_fuzzer_* /curl-bins/afl/

# 2) Build gcov-instrumented curl-fuzzer for coverage
WORKDIR ${SUBJECTS_DIR}/curl-fuzzer-gcovr
RUN autoreconf -fi
RUN export INSTALLDIR=/curl-lib/gcovr/ && \
    CC="gcc" CXX="g++" ./configure --disable-shared --enable-code-coverage && \
    CC="gcc" CXX="g++" make -j"$(nproc)" && \
    mkdir -p /curl-bins/gcovr && \
    cp curl_fuzzer_* /curl-bins/gcovr/

# 3) Build original curl-fuzzer for AutoTrace instrumentation
WORKDIR ${SUBJECTS_DIR}/curl-fuzzer
RUN autoreconf -fi
RUN export INSTALLDIR=/curl-lib/ori && \
    CC="gcc -g -O0" CXX="g++ -g -O0" ./configure --disable-shared && \
    make -j"$(nproc)" && \
    mkdir -p /curl-bins/bin && \
    cp curl_fuzzer_* /curl-bins/bin/ && \
    cd /${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument /curl-bins/bin/curl_fuzzer_http

RUN pip install openai

# Create fuzzing directory
WORKDIR /fuzzing
RUN mkdir -p ./input ./output
RUN pwd && ls -lah
COPY ./shared/seeds/curl/seed /fuzzing/input/
COPY ./shared/run_fuzzer.sh .
RUN chmod +x ./run_fuzzer.sh

CMD ["/bin/bash"]

