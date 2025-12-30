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
ENV  LLVM_CONFIG=/usr/bin/llvm-config-12

#----------------------- Fetch Subject Sources ---------------------------

RUN mkdir -p /subjects

WORKDIR /subjects
RUN wget https://ftp.gnu.org/gnu/bc/bc-1.08.2.tar.gz && \
    tar -xvzf bc-1.08.2.tar.gz && \
    cp -r bc-1.08.2 bc-ori && \
    cp -r bc-1.08.2 bc-afl && \
    cp -r bc-1.08.2 bc-gcovr

RUN wget https://ftp.gnu.org/gnu/automake/automake-1.17.tar.gz && \
    tar xzf automake-1.17.tar.gz && \
    cd automake-1.17 && \
    ./configure && \
    make && \
    make install && \
    cd .. && \
    rm -rf automake-1.17 automake-1.17.tar.gz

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

# Build bc with different instrumentation
RUN cd ${SUBJECTS_DIR}/bc-afl && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ ./configure && \
    make -j$(nproc)

RUN cd ${SUBJECTS_DIR}/bc-gcovr && \
    CC="gcc -fprofile-arcs -ftest-coverage" CXX="g++ -fprofile-arcs -ftest-coverage" ./configure && \
    make -j$(nproc)

# Instrument libxml2 with AutoTrace
RUN cd ${SUBJECTS_DIR}/bc-ori && \
    CFLAGS="-O0 -g" ./configure && \
    make -j$(nproc) && \
    cd ${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/bc-ori/bc/bc

# ----------------- Setup hyllfuzz ---------------------------------

RUN ls -la /hyllfuzz
RUN pip install openai

WORKDIR /fuzzing

# COPY ./run_fuzzer.sh
# ENTRYPOINT ["/hyllfuzz/run-subject.sh"]
CMD ['/bin/bash']
