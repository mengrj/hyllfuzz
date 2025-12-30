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
    libreadline-dev \
    python3 \
    python3-pip \
    ca-certificates \
    bison \
    re2c \
    libxml2-dev \
    libsqlite3-dev \
    libonig-dev \
    libcurl4-openssl-dev \
    libpng-dev \
    libbz2-dev \
    clang-12 \
    clang++-12 \
    llvm-12-dev \
    llvm-12 \
    gcovr \
    xxd \
    unzip \
    && apt-get clean

# Set up clang and LLVM
RUN ln -sf /usr/bin/clang-12 /usr/bin/clang
RUN ln -sf /usr/bin/clang++-12 /usr/bin/clang++
ENV LLVM_CONFIG=/usr/bin/llvm-config-12

# Copy hyllfuzz and compile it
ARG HYLLFUZZ_HOST_DIR
COPY ${HYLLFUZZ_HOST_DIR} /hyllfuzz
RUN cd /hyllfuzz/ && make && cd llvm_mode && make && cd .. && make install

# Build AutoBug tool
WORKDIR /hyllfuzz/agent/AutoBug
RUN git clean -d -f
RUN bash -x build.sh

# Create directories
RUN mkdir -p ${SUBJECTS_DIR}
WORKDIR ${SUBJECTS_DIR}

# Get PHP source code
RUN git clone https://github.com/php/php-src.git php
WORKDIR ${SUBJECTS_DIR}/php
RUN git checkout PHP-8.4.6
RUN ./buildconf --force
RUN sed -i.bak 's/return __builtin_cpu_supports("ssse3");/return 0; \/\* Patched for AFL ssse3 bug \*\//g' Zend/zend_cpuinfo.h

WORKDIR ${SUBJECTS_DIR}
RUN cp -r php php-ori
RUN cp -r php php-gcovr

# 1) Build AFL-instrumented PHP with ASAN
WORKDIR ${SUBJECTS_DIR}/php
RUN mkdir -p /php-bins/afl
RUN CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ ./configure \
    --prefix=/php-bins/afl \
    --disable-cgi \
    --enable-cli \
    --disable-shared \
    --enable-debug \
    --enable-pcntl \
    --with-readline \
    --without-pear \
    --with-zlib \
    --without-iconv && \
    make -j"$(nproc)" && \
    make install

# 2) Build gcov-instrumented PHP for coverage
WORKDIR ${SUBJECTS_DIR}/php-gcovr
RUN mkdir -p /php-bins/gcovr
RUN CC="gcc -fprofile-arcs -ftest-coverage" CXX="g++ -fprofile-arcs -ftest-coverage"  ./configure \
    --prefix=/php-bins/gcovr \
    --disable-cgi \
    --enable-cli \
    --disable-shared \
    --enable-debug \
    --enable-pcntl \
    --with-readline \
    --without-pear \
    --with-zlib \
    --without-iconv && \
    make -j"$(nproc)" && \
    make install

# 3) Build original PHP for AutoTrace instrumentation
WORKDIR ${SUBJECTS_DIR}/php-ori
RUN mkdir -p /php-bins/ori
RUN CC="gcc -O0 -g" CXX="g++ -O0 -g" ./configure \
    --prefix=/php-bins/ori \
    --disable-cgi \
    --enable-cli \
    --disable-shared \
    --enable-debug \
    --enable-pcntl \
    --with-readline \
    --without-pear \
    --with-zlib \
    --without-iconv && \
    make -j"$(nproc)" && \
    make install && \
    cd ${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument /php-bins/ori/bin/php

RUN pip install openai

# Create fuzzing directory
WORKDIR /fuzzing
RUN mkdir -p ./input ./output
COPY ./shared/seeds/php/* /fuzzing/input/
COPY ./shared/run_fuzzer.sh .
RUN chmod +x ./run_fuzzer.sh

CMD ["/bin/bash"]

