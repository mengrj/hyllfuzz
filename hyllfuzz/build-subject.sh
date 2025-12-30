#!/bin/bash

SUBJECTS_DIR=/home/ruijie/hybrid-fuzzing/subjects
AFL_AGENT_DIR=/home/ruijie/hybrid-fuzzing/afl-agent

####################################################################################################
# Build libxml2 subject; Status: Done
####################################################################################################
# Insturment with afl-clang-fast
cd ${SUBJECTS_DIR}/libxml2/ || exit
./autogen.sh
CC=${AFL_AGENT_DIR}/afl-clang-fast CXX=${AFL_AGENT_DIR}/afl-clang-fast++ ./configure --disable-shared
make clean && make xmllint

# Instrument with AutoTrace
cd ${SUBJECTS_DIR}/libxml2-ori/ || exit
./autogen.sh
CFLAGS="-O0 -g" ./configure --disable-shared
make clean && make xmllint
cd "${AFL_AGENT_DIR}"/agent/AutoBug || exit
./AutoTrace instrument ${SUBJECTS_DIR}/libxml2-ori/xmllint

# ####################################################################################################
# # Build libtiff subject; Status: Done
# ####################################################################################################
# # Insturment with afl-clang-fast
# cd ${SUBJECTS_DIR}/libtiff/ || exit
# ./autogen.sh
# CC=${AFL_AGENT_DIR}/afl-clang-fast CXX=${AFL_AGENT_DIR}/afl-clang-fast++ ./configure --disable-shared
# make clean && make

# # Instrument with AutoTrace
# cd ${SUBJECTS_DIR}/libtiff-ori/ || exit
# ./autogen.sh
# CFLAGS="-O0 -g" CXXFLAGS="-O0 -g" ./configure --disable-shared
# make clean && make
# cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
# ./AutoTrace instrument ${SUBJECTS_DIR}/libtiff-ori/tools/tiffinfo

# ####################################################################################################
# # Build libjpeg-turbo subject; Status: Done
# ####################################################################################################
# # Insturment with afl-clang-fast
# cd ${SUBJECTS_DIR}/libjpeg-turbo/ || exit
# rm -rf build && mkdir build && cd build || exit
# cmake -DCMAKE_C_COMPILER=${AFL_AGENT_DIR}/afl-clang-fast -DENABLE_SHARED=OFF -DWITH_FUZZ=OFF ..
# make clean && make

# # Instrument with AutoTrace
# cd ${SUBJECTS_DIR}/libjpeg-turbo-ori/ || exit
# rm -rf build && mkdir build && cd build || exit
# cmake -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_FLAGS="-O0" -DENABLE_SHARED=OFF -DWITH_FUZZ=OFF ..
# make clean && make
# cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
# ./AutoTrace instrument ${SUBJECTS_DIR}/libjpeg-turbo-ori/build/djpeg-static

# ####################################################################################################
# # Build libpng subject; Status: Done
# ####################################################################################################
# # Insturment with afl-clang-fast
# cd ${SUBJECTS_DIR}/libpng/ || exit
# CC=${AFL_AGENT_DIR}/afl-clang-fast CXX=${AFL_AGENT_DIR}/afl-clang-fast++ ./configure --enable-shared=no
# make clean && make

# # Instrument with AutoTrace
# cd ${SUBJECTS_DIR}/libpng-ori/ || exit
# CFLAGS="-O0 -g" CXXFLAGS="-O0 -g" ./configure --enable-shared=no
# make clean && make
# cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
# ./AutoTrace instrument ${SUBJECTS_DIR}/libpng-ori/pngtest

# ####################################################################################################
# # Build file subject; Status: Done
# ####################################################################################################
# # Insturment with afl-clang-fast
# cd ${SUBJECTS_DIR}/file/ || exit
# libtoolize
# autoreconf -i
# CC=${AFL_AGENT_DIR}/afl-clang-fast CXX=${AFL_AGENT_DIR}/afl-clang-fast++ ./configure --enable-shared=no
# make clean && make

# # Instrument with AutoTrace
# cd ${SUBJECTS_DIR}/file-ori/ || exit
# libtoolize
# autoreconf -i
# CFLAGS="-O0 -g" CXXFLAGS="-O0 -g" ./configure --enable-shared=no
# make clean && make
# cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
# ./AutoTrace instrument ${SUBJECTS_DIR}/file-ori/src/file

####################################################################################################
# Build binutils subject: objdump, nm-new, readelf, as-new, tcpdump, cxxfilt, strings, size, ar
####################################################################################################
# Insturment with afl-clang-fast
cd ${SUBJECTS_DIR}/binutils-gdb/ || exit
make clean
find ./ \( -name "config.status" -o -name "config.cache" -o -name "config.log" \) -exec rm -rf {} +
CC=${AFL_AGENT_DIR}/afl-clang-fast CXX=${AFL_AGENT_DIR}/afl-clang-fast++ LDFLAGS="-no-pie" ./configure --disable-shared --disable-gdb
make -j"$(nproc)"

# Instrument with AutoTrace
cd ${SUBJECTS_DIR}/binutils-gdb-ori/ || exit
make clean
find ./ \( -name "config.status" -o -name "config.cache" -o -name "config.log" \) -exec rm -rf {} +
CFLAGS="-O0 -g" CXXFLAGS="-O0 -g" ./configure --disable-shared --disable-gdb
make -j"$(nproc)"
cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
./AutoTrace instrument ${SUBJECTS_DIR}/binutils-gdb-ori/binutils/cxxfilt
./AutoTrace instrument ${SUBJECTS_DIR}/binutils-gdb-ori/binutils/strings
./AutoTrace instrument ${SUBJECTS_DIR}/binutils-gdb-ori/gas/as-new

# ####################################################################################################
# # Build tcpdump subject
# ####################################################################################################
# # Insturment with afl-clang-fast
# cd ${SUBJECTS_DIR}/tcpdump/ || exit
# ./autogen.sh
# CC=${AFL_AGENT_DIR}/afl-clang-fast ./configure
# make clean && make

# # Instrument with AutoTrace
# cd ${SUBJECTS_DIR}/tcpdump-ori/ || exit
# ./autogen.sh
# CFLAGS="-O0 -g" ./configure
# make clean && make
# cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
# ./AutoTrace instrument ${SUBJECTS_DIR}/tcpdump-ori/tcpdump

# ####################################################################################################
# # Build bash subject
# ####################################################################################################
# # Insturment with afl-clang-fast
# cd ${SUBJECTS_DIR}/bash/ || exit
# CC=${AFL_AGENT_DIR}/afl-clang-fast ./configure
# make clean && make

# # Instrument with AutoTrace
# cd ${SUBJECTS_DIR}/bash-ori/ || exit
# CFLAGS="-O0 -g" ./configure
# make clean && make
# cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
# ./AutoTrace instrument ${SUBJECTS_DIR}/bash-ori/bash

####################################################################################################
# Build cJson subject
####################################################################################################
# Insturment with afl-clang-fast
cd ${SUBJECTS_DIR}/cJSON/ || exit
cd fuzzing || exit
./afl.sh ${AFL_AGENT_DIR}/afl-clang-fast

# Instrument with AutoTrace
cd ${SUBJECTS_DIR}/cJSON-ori/ || exit
cd fuzzing || exit
./afl.sh clang "-O0 -g"
cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
./AutoTrace instrument ${SUBJECTS_DIR}/cJSON-ori/fuzzing/afl-build/fuzzing/afl-main

# ####################################################################################################
# # Build php-src subject
# ####################################################################################################
# # Insturment with afl-clang-fast
# cd ${SUBJECTS_DIR}/php-src/ || exit
# ./buildconf
# CC=${AFL_AGENT_DIR}/afl-clang-fast ./configure
# make clean && make -j"$(nproc)"

# # Instrument with AutoTrace
# cd ${SUBJECTS_DIR}/php-src-ori/ || exit
# ./buildconf
# CFLAGS="-O0 -g" ./configure
# make clean && make -j"$(nproc)"
# cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
# ./AutoTrace instrument ${SUBJECTS_DIR}/php-src-ori/sapi/cli/php

# ####################################################################################################
# # Build mruby subject
# ####################################################################################################
# # Insturment with afl-clang-fast
# cd ${SUBJECTS_DIR}/mruby/ || exit
# CC=${AFL_AGENT_DIR}/afl-clang-fast ./minirake

# # Instrument with AutoTrace
# cd ${SUBJECTS_DIR}/mruby-ori/ || exit
# CFLAGS="-O0 -g" CXXFLAGS="-O0 -g" ./minirake
# cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
# ./AutoTrace instrument ${SUBJECTS_DIR}/mruby-ori/build/host/bin/mruby

####################################################################################################
# Build mujs subject
####################################################################################################
# Insturment with afl-clang-fast
cd ${SUBJECTS_DIR}/mujs/ || exit
make clean && CC=${AFL_AGENT_DIR}/afl-clang-fast make

# Instrument with AutoTrace
cd ${SUBJECTS_DIR}/mujs-ori/ || exit
make clean && CFLAGS="-O0 -g" make
cd ${AFL_AGENT_DIR}/agent/AutoBug || exit
./AutoTrace instrument ${SUBJECTS_DIR}/mujs-ori/build/debug/mujs
