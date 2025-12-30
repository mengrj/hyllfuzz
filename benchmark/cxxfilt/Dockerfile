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

RUN wget https://ftp.gnu.org/gnu/binutils/binutils-2.43.tar.gz \
    && tar -xzf binutils-2.43.tar.gz \
    && rm binutils-2.43.tar.gz \
    && mv binutils-2.43/ binutils-gdb/ \
    && cp -r binutils-gdb binutils-gdb-ori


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

# Build binutils
RUN cd ${SUBJECTS_DIR}/binutils-gdb && \
    find ./ \( -name "config.status" -o -name "config.cache" -o -name "config.log" \) -exec rm -rf {} + && \
    CC=${HYLLFUZZ_DIR}/afl-clang-fast CXX=${HYLLFUZZ_DIR}/afl-clang-fast++ LDFLAGS="-no-pie" ./configure --disable-shared --disable-gdb && \
    make -j$(nproc)

RUN mkdir /subjects/binutils/
RUN mkdir ${SUBJECTS_DIR}/binutils/afl && cd ${SUBJECTS_DIR}/binutils-gdb/ && \
    cp binutils/objdump binutils/nm-new binutils/readelf gas/as-new binutils/cxxfilt binutils/strings binutils/size binutils/ar ${SUBJECTS_DIR}/binutils/afl/
    

RUN cd ${SUBJECTS_DIR}/binutils-gdb && \
    make distclean && \
    find ./ \( -name "config.status" -o -name "config.cache" -o -name "config.log" \) -exec rm -rf {} + && \
    CC="gcc -fprofile-arcs -ftest-coverage" CXX="g++ -fprofile-arcs -ftest-coverage" LDFLAGS="-no-pie" ./configure --disable-shared --disable-gdb && \
    make -j$(nproc)

RUN mkdir ${SUBJECTS_DIR}/binutils/gcovr && cd ${SUBJECTS_DIR}/binutils-gdb/ && \
    cp binutils/objdump binutils/nm-new binutils/readelf gas/as-new binutils/cxxfilt binutils/strings binutils/size binutils/ar /${SUBJECTS_DIR}/binutils/gcovr/
    

# Instrument binutils with AutoTrace
RUN cd ${SUBJECTS_DIR}/binutils-gdb-ori && \
    find ./ \( -name "config.status" -o -name "config.cache" -o -name "config.log" \) -exec rm -rf {} + && \
    CFLAGS="-O0 -g" CXXFLAGS="-O0 -g" ./configure --disable-shared --disable-gdb && \
    make -j$(nproc) && \
    cd ${HYLLFUZZ_DIR}/agent/AutoBug && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/binutils-gdb-ori/binutils/cxxfilt && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/binutils-gdb-ori/binutils/strings && \
    ./AutoTrace instrument ${SUBJECTS_DIR}/binutils-gdb-ori/gas/as-new

# ----------------- Setup hyllfuzz ---------------------------------

RUN ls -la /hyllfuzz
RUN pip install openai

WORKDIR /fuzzing

# COPY ./run_fuzzer.sh
# ENTRYPOINT ["/hyllfuzz/run-subject.sh"]
CMD ['/bin/bash']
