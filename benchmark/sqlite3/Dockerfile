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
    make \
    libreadline-dev \
    tcl \
    zlib1g-dev \
    && apt-get clean

RUN ln -sf /usr/bin/clang-12 /usr/bin/clang
RUN ln -sf /usr/bin/clang++-12 /usr/bin/clang++
ENV LLVM_CONFIG=/usr/bin/llvm-config-12

RUN mkdir -p ${SUBJECTS_DIR}
WORKDIR ${SUBJECTS_DIR}

RUN mkdir -p sqlite3 && \
    cd sqlite3 && \
    curl 'https://www.sqlite.org/src/tarball/sqlite.tar.gz' -o sqlite3.tar.gz && \
    tar xzf sqlite3.tar.gz --strip-components=1 && rm sqlite3.tar.gz


ARG HYLLFUZZ_HOST_DIR 
COPY ${HYLLFUZZ_HOST_DIR} /hyllfuzz
RUN cd /hyllfuzz/ && make && cd llvm_mode && make && cd .. && make install

WORKDIR /hyllfuzz/agent/AutoBug
RUN git clean -d -f
RUN bash -x build.sh

RUN find / -type f -name e9tool

# ------------------- Build Subjects -------------------------------

WORKDIR ${SUBJECTS_DIR}/sqlite3

ENV CFLAGS="-DSQLITE_MAX_LENGTH=128000000 \
            -DSQLITE_MAX_SQL_LENGTH=128000000 \
            -DSQLITE_MAX_MEMORY=25000000 \
            -DSQLITE_PRINTF_PRECISION_LIMIT=1048576 \
            -DSQLITE_DEBUG=1 \
            -DSQLITE_MAX_PAGE_COUNT=16384"

RUN mkdir fuzz && cd fuzz && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ ../configure --disable-shared LDFLAGS="-lm" && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ make -j"$(nproc)"

WORKDIR ${SUBJECTS_DIR}/sqlite3
ENV CFLAGS="-fprofile-arcs -ftest-coverage -DSQLITE_MAX_LENGTH=128000000 \
            -DSQLITE_MAX_SQL_LENGTH=128000000 \
            -DSQLITE_MAX_MEMORY=25000000 \
            -DSQLITE_PRINTF_PRECISION_LIMIT=1048576 \
            -DSQLITE_DEBUG=1 \
            -DSQLITE_MAX_PAGE_COUNT=16384"
RUN mkdir gcov && cd gcov && \
    CC="gcc $CFLAGS" CXX="g++ $CFLAGS" ../configure --disable-shared LDFLAGS="-lm" && \
    make -j"$(nproc)"

# Instrument lua with AutoTrace
WORKDIR ${SUBJECTS_DIR}/sqlite3
ENV CFLAGS="-O0 -g -DSQLITE_MAX_LENGTH=128000000 \
            -DSQLITE_MAX_SQL_LENGTH=128000000 \
            -DSQLITE_MAX_MEMORY=25000000 \
            -DSQLITE_PRINTF_PRECISION_LIMIT=1048576 \
            -DSQLITE_DEBUG=1 \
            -DSQLITE_MAX_PAGE_COUNT=16384"
RUN mkdir ori && cd ori && \
    CC="gcc $CFLAGS" CXX="g++ $CFLAGS" ../configure --disable-shared LDFLAGS="-lm" && \
    make -j"$(nproc)" && \
    cd ${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/sqlite3/ori/sqlite3

RUN pip install openai
WORKDIR /fuzzing
RUN mkdir -p ./input ./output
COPY ./shared/seeds/sqlite3/analyze.test /fuzzing/input/
COPY ./shared/run_fuzzer.sh .


CMD ["/bin/bash"]
