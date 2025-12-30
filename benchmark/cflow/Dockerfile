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
    automake \
    && apt-get clean

RUN ln -sf /usr/bin/clang-12 /usr/bin/clang
RUN ln -sf /usr/bin/clang++-12 /usr/bin/clang++
ENV LLVM_CONFIG=/usr/bin/llvm-config-12

# Create directory structure
RUN mkdir -p /subjects

# Fetch cflow source
WORKDIR /subjects
RUN wget https://ftp.gnu.org/gnu/cflow/cflow-1.7.tar.gz && \
    tar -xzf cflow-1.7.tar.gz && \
    rm cflow-1.7.tar.gz && \
    mv cflow-1.7 cflow && \
    cp -r cflow cflow-ori && \
    cp -r cflow cflow-gcovr

# Build AFL
ARG HYLLFUZZ_HOST_DIR 
COPY ${HYLLFUZZ_HOST_DIR} /hyllfuzz
RUN cd /hyllfuzz/ && make && cd llvm_mode && make && cd .. && make install

# Build e9patch/tool
WORKDIR /hyllfuzz/agent/AutoBug
RUN git clean -d -f
RUN bash -x build.sh

WORKDIR ${SUBJECTS_DIR}/cflow
RUN mkdir -p ${SUBJECTS_DIR}/bins/afl && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast \
    CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ \
    ./configure && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast \
    CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ \
    make -j$(nproc) && \
    cp src/cflow ${SUBJECTS_DIR}/bins/afl/

RUN wget https://ftp.gnu.org/gnu/automake/automake-1.15.tar.gz && \
    tar xzf automake-1.15.tar.gz && \
    cd automake-1.15 && \
    ./configure && \
    make && \
    make install && \
    cd .. && \
    rm -rf automake-1.15 automake-1.15.tar.gz

# Build cflow with gcovr instrumentation
WORKDIR ${SUBJECTS_DIR}/cflow-gcovr
RUN mkdir -p ${SUBJECTS_DIR}/bins/gcovr && \
    CC="gcc -fprofile-arcs -ftest-coverage" \
    CXX="g++ -fprofile-arcs -ftest-coverage" \
    ./configure && \
    make -j$(nproc) && \
    cp src/cflow ${SUBJECTS_DIR}/bins/gcovr/

# Build cflow for AutoTrace
WORKDIR ${SUBJECTS_DIR}/cflow-ori
RUN CFLAGS="-O0 -g" CXXFLAGS="-O0 -g" ./configure && \
    make -j$(nproc) && \
    cd ${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/cflow-ori/src/cflow

# Setup fuzzing environment
WORKDIR /fuzzing
RUN mkdir -p ./input ./output
COPY ./shared/seeds/cflow/whoami.c /fuzzing/input
COPY ./shared/run_fuzzer.sh .
RUN pip install openai

CMD ['/bin/bash']
