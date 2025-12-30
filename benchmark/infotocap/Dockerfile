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
    python3 \
    python3-pip \
    ca-certificates \
    clang-12 \
    clang++-12 \
    llvm-12-dev \
    llvm-12 \
    gcovr \
    xxd \
    unzip \
    gawk \
    && apt-get clean

# Set up clang and LLVM
RUN ln -sf /usr/bin/clang-12 /usr/bin/clang
RUN ln -sf /usr/bin/clang++-12 /usr/bin/clang++
ENV LLVM_CONFIG=/usr/bin/llvm-config-12

# Create directories
RUN mkdir -p ${SUBJECTS_DIR}
WORKDIR ${SUBJECTS_DIR}

# Get ncurses source code
RUN git clone https://github.com/mirror/ncurses.git
WORKDIR ${SUBJECTS_DIR}/ncurses
# Use stable version
RUN git checkout v6.4
WORKDIR ${SUBJECTS_DIR}
RUN cp -r ncurses ncurses-ori
RUN cp -r ncurses ncurses-gcovr
RUN cp -r ncurses ncurses-afl

# Copy hyllfuzz and compile it
ARG HYLLFUZZ_HOST_DIR
COPY ${HYLLFUZZ_HOST_DIR} /hyllfuzz
RUN cd /hyllfuzz/ && make && cd llvm_mode && make && cd .. && make install

# Build AutoBug tool
WORKDIR /hyllfuzz/agent/AutoBug
RUN git clean -d -f
RUN bash -x build.sh

# 1) Build AFL-instrumented ncurses
WORKDIR ${SUBJECTS_DIR}/ncurses-afl
RUN mkdir -p /ncurses-bins/afl
RUN CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ ./configure \
    --disable-shared \
    --prefix=/ncurses-bins/afl && \
    make -j"$(nproc)" && \
    make install

# 2) Build gcov-instrumented ncurses for coverage
WORKDIR ${SUBJECTS_DIR}/ncurses-gcovr
RUN mkdir -p /ncurses-bins/gcovr
RUN CC="gcc -fprofile-arcs -ftest-coverage" CXX="g++ -fprofile-arcs -ftest-coverage" ./configure \
    --disable-shared \
    --prefix=/ncurses-bins/gcovr && \
    make -j"$(nproc)" && \
    make install

# 3) Build original ncurses for AutoTrace instrumentation
WORKDIR ${SUBJECTS_DIR}/ncurses-ori
RUN CC="gcc -g -O0" CXX="g++ -g -O0" ./configure \
    --disable-shared && \
    make -j"$(nproc)" && \
    ln -s ./progs/tic infotocap && \
    cd ${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/ncurses-ori/infotocap

RUN pip install openai

# Create fuzzing directory
WORKDIR /fuzzing
RUN mkdir -p ./input ./output

COPY ./shared/seeds/infotocap/seed /fuzzing/input
COPY ./shared/run_fuzzer.sh .
RUN chmod +x ./run_fuzzer.sh

CMD ["/bin/bash"]

