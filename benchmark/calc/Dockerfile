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

RUN apt-get update && apt-get install -y libreadline-dev libncurses5-dev libncursesw5-dev man-db
WORKDIR /subjects
COPY ./calc/calc.patch /subjects/calc.patch
RUN git clone https://github.com/lcn2/calc.git && \
    cd calc && \
    git checkout v2.16.0.0 && \
    patch -p1 < /subjects/calc.patch && \
    cd .. && \
    cp -r calc calc-ori && \
    cp -r calc calc-afl && \
    cp -r calc calc-gcovr

RUN apt-get clean && rm -rf /var/lib/apt/lists/*

# ------------------ Build AFL -----------------------
ARG HYLLFUZZ_HOST_DIR 
COPY ${HYLLFUZZ_HOST_DIR} /hyllfuzz
RUN cd /hyllfuzz/ && make && cd llvm_mode && make && cd .. && make install
# ------------------ Build e9patch/tool ---------------------------

WORKDIR /hyllfuzz/agent/AutoBug

RUN git clean -d -f
RUN bash -x build.sh

RUN find / -type f -name e9tool

# ------------------- Build Subjects -------------------------------

WORKDIR /

# Build calc
RUN cd ${SUBJECTS_DIR}/calc-afl && \
    CCC="afl-clang-fast" make target=Linux BLD_TYPE=calc-static-only

RUN cd ${SUBJECTS_DIR}/calc-gcovr && \
    CCC="gcc -fprofile-arcs -ftest-coverage" make target=Linux BLD_TYPE=calc-static-only

# Instrument calc with AutoTrace
RUN cd ${SUBJECTS_DIR}/calc-ori && \
    CCC="gcc -O0 -g" make target=Linux BLD_TYPE=calc-static-only && \
    cd ${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/calc-ori/calc

# ----------------- Setup hyllfuzz ---------------------------------

RUN ls -la /hyllfuzz
RUN pip install openai

WORKDIR /fuzzing

# COPY ./run_fuzzer.sh
# ENTRYPOINT ["/hyllfuzz/run-subject.sh"]
CMD ['/bin/bash']
