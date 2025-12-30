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
RUN wget  https://download.gnome.org/sources/libxml2/2.13/libxml2-2.13.4.tar.xz \
    && tar -xvf libxml2-2.13.4.tar.xz \
    && rm libxml2-2.13.4.tar.xz \
    && mv libxml2-2.13.4 libxml2 \
    && cp -r libxml2 libxml2-ori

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

# Build libxml2
RUN cd ${SUBJECTS_DIR}/libxml2 && \
    ./autogen.sh && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ ./configure --disable-shared && \
    make clean && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ make xmllint && \
    cp ./xmllint ./xmllint_afl && \
    make clean && \
    ./autogen.sh && \
    CC="gcc -fprofile-arcs -ftest-coverage" CXX="g++ -fprofile-arcs -ftest-coverage" ./configure --disable-shared && \
    make clean && make xmllint && cp ./xmllint ./xmllint_gcovr && \
    mv ./xmllint_afl ./xmllint

# Instrument libxml2 with AutoTrace
RUN cd ${SUBJECTS_DIR}/libxml2-ori && \
    ./autogen.sh && \
    CFLAGS="-O0 -g" ./configure --disable-shared && \
    make clean && make xmllint && \
    cd ${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/libxml2-ori/xmllint

# ----------------- Setup hyllfuzz ---------------------------------

RUN ls -la /hyllfuzz
RUN pip install openai

WORKDIR /fuzzing

# COPY ./run_fuzzer.sh
# ENTRYPOINT ["/hyllfuzz/run-subject.sh"]
CMD ['/bin/bash']
