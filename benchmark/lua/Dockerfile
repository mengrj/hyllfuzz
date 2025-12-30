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
    libreadline-dev \
    && apt-get clean

RUN ln -sf /usr/bin/clang-12 /usr/bin/clang
RUN ln -sf /usr/bin/clang++-12 /usr/bin/clang++
ENV LLVM_CONFIG=/usr/bin/llvm-config-12

#----------------------- Fetch Subject Sources ---------------------------

RUN mkdir -p /subjects

WORKDIR /subjects

RUN git clone https://github.com/lua/lua.git lua 
RUN git -C lua checkout b4b616bdf2beb161b89930cc71a06936e8531b2c 

COPY ./lua/lua.patch /subjects/lua.patch
RUN patch -p1 -d /subjects/lua < /subjects/lua.patch
RUN cp -r lua lua-ori && cp -r lua lua-gcovr

# Build AFL
ARG HYLLFUZZ_HOST_DIR 
COPY ${HYLLFUZZ_HOST_DIR} /hyllfuzz
RUN cd /hyllfuzz/ && make && cd llvm_mode && make && cd .. && make install

# Build e9patch/tool
WORKDIR /hyllfuzz/agent/AutoBug
RUN git clean -d -f
RUN bash -x build.sh


# ------------------- Build Subjects -------------------------------

WORKDIR /

# Build lua
RUN cd ${SUBJECTS_DIR}/lua && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ make -j$(nproc) liblua.a && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ make -j$(nproc) lua

RUN cd ${SUBJECTS_DIR}/lua-gcovr/ && \
    CC="gcc -fprofile-arcs -ftest-coverage" CXX="g++ -fprofile-arcs -ftest-coverage" make -j$(nproc) liblua.a && \
    CC="gcc -fprofile-arcs -ftest-coverage" CXX="g++ -fprofile-arcs -ftest-coverage" make -j$(nproc) lua


# Build jq for AutoTrace
RUN cd ${SUBJECTS_DIR}/lua-ori/ && \
    CFLAGS="-O0 -g" CXXFLAGS="-O0 -g" make -j$(nproc) liblua.a && \
    CFLAGS="-O0 -g" CXXFLAGS="-O0 -g" make -j$(nproc) lua && \
    cd /${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/lua-ori/lua

# Setup fuzzing environment

RUN pip install openai
WORKDIR /fuzzing
RUN mkdir -p ./input ./output
COPY ./shared/seeds/lua/code.lua /fuzzing/input/
COPY ./shared/run_fuzzer.sh .

CMD ['/bin/bash']
