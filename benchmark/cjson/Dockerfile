FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive
ENV SUBJECTS_DIR=/subjects
ENV HYLLFUZZ_DIR=/hyllfuzz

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
    liblzma-dev \
    libicu-dev \
    bison \
    flex \
    texinfo \
    libedit-dev \
    gcovr \
    clang-12 \
    clang++-12 \
    llvm-12-dev \
    llvm-12 \
    xxd \
    unzip \
    && apt-get clean

RUN ln -sf /usr/bin/clang-12 /usr/bin/clang
RUN ln -sf /usr/bin/clang++-12 /usr/bin/clang++
ENV LLVM_CONFIG=/usr/bin/llvm-config-12

#----------------------- Fetch Subject Sources ---------------------------

RUN mkdir -p /subjects

WORKDIR /subjects

RUN git clone https://github.com/mengrj/cJSON.git \
    && cp -r cJSON cJSON-ori


RUN apt-get clean && rm -rf /var/lib/apt/lists/*

# ------------------ Build AFL -----------------------
ARG HYLLFUZZ_HOST_DIR 
COPY ${HYLLFUZZ_HOST_DIR} /hyllfuzz
RUN cd /hyllfuzz/ && make && cd llvm_mode && make && cd .. && make install
# ------------------ Build e9patch/tool ---------------------------

WORKDIR /hyllfuzz/agent/AutoBug

RUN git clean -d -f
Run bash -x build.sh

RUN find / -type f -name e9tool

# ------------------- Build Subjects -------------------------------

WORKDIR /

# Build cJSON
RUN cd ${SUBJECTS_DIR}/cJSON/fuzzing && \
    ./afl.sh ${HYLLFUZZ_DIR}/afl-clang-fast && \
    mv ${SUBJECTS_DIR}/cJSON/fuzzing/afl-build ${SUBJECTS_DIR}/cJSON/afl-build_afl

RUN cd ${SUBJECTS_DIR}/cJSON/ && \
    mkdir build_gcovr && cd build_gcovr && \
    CC="gcc -fprofile-arcs -ftest-coverage" \
    CXX="g++ -fprofile-arcs -ftest-coverage" \
    cmake -DBUILD_SHARED_LIBS=OFF -DENABLE_CJSON_TEST=OFF .. && \
    make -j$(nproc) && \
    gcc ${SUBJECTS_DIR}/cJSON/fuzzing/afl.c -I. ${SUBJECTS_DIR}/cJSON/build_gcovr/libcjson.a -lgcov -o cjson_gcovr

# Instrument cJSON with AutoTrace
RUN cd ${SUBJECTS_DIR}/cJSON-ori/fuzzing && \
    ./afl.sh clang "-O0 -g" && \
    cd ${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/cJSON-ori/fuzzing/afl-build/fuzzing/afl-main

# ----------------- Setup hyllfuzz ---------------------------------

RUN ls -la /hyllfuzz
RUN pip install openai

WORKDIR /fuzzing

# COPY ./run_fuzzer.sh
# ENTRYPOINT ["/hyllfuzz/run-subject.sh"]
CMD ['/bin/bash']
