#!/bin/bash

############################################################
# Examples about how to run hyllfuzz on different subjects #
############################################################

SUBJECTS_DIR=${SUBJECTS_DIR}
HYLLFUZZ_DIR=${HYLLFUZZ_DIR}

# Run libxml2 subject
python3 ${HYLLFUZZ_DIR}/run.py \
    --input_dir ${SUBJECTS_DIR}/libxml2/input/ \
    --output_dir ${SUBJECTS_DIR}/libxml2/output/ \
    --subject_name libxml2 \
    --afl_subject ${SUBJECTS_DIR}/libxml2/xmllint \
    --agent_subject ${HYLLFUZZ_DIR}/agent/AutoBug/xmllint.autotrace \
    --source_code_dir ${SUBJECTS_DIR}/libxml2-ori/ \
    --args="--recover @@" \
    --fuzzer ${HYLLFUZZ_DIR}/afl-fuzz \
    --agent_dir ${HYLLFUZZ_DIR}/agent/

# Run cJSON subject
python3 ${HYLLFUZZ_DIR}/run.py \
    --input_dir ${SUBJECTS_DIR}/cJSON/fuzzing/inputs/ \
    --output_dir ${SUBJECTS_DIR}/cJSON/output/ \
    --subject_name cJSON \
    --afl_subject ${SUBJECTS_DIR}/cJSON/fuzzing/afl-build/fuzzing/afl-main \
    --agent_subject ${HYLLFUZZ_DIR}/agent/AutoBug/afl-main.autotrace \
    --source_code_dir ${SUBJECTS_DIR}/cJSON-ori/ \
    --args="@@" \
    --fuzzer ${HYLLFUZZ_DIR}/afl-fuzz \
    --agent_dir ${HYLLFUZZ_DIR}/agent/

# Run binutils: cxxfilt subject
python3 ${HYLLFUZZ_DIR}/run.py \
    --input_dir ${SUBJECTS_DIR}/binutils-gdb/seeds-cxxfilt/ \
    --output_dir ${SUBJECTS_DIR}/binutils-gdb/output-cxxfilt/ \
    --subject_name "cxxfilt from binutils" \
    --afl_subject ${SUBJECTS_DIR}/binutils-gdb/binutils/cxxfilt \
    --agent_subject ${HYLLFUZZ_DIR}/agent/AutoBug/cxxfilt.autotrace \
    --source_code_dir ${SUBJECTS_DIR}/binutils-gdb-ori/ \
    --fuzzer ${HYLLFUZZ_DIR}/afl-fuzz \
    --agent_dir ${HYLLFUZZ_DIR}/agent/

# Run binutils: strings subject
python3 ${HYLLFUZZ_DIR}/run.py \
    --input_dir ${SUBJECTS_DIR}/binutils-gdb/seeds-strings/ \
    --output_dir ${SUBJECTS_DIR}/binutils-gdb/output-strings/ \
    --subject_name "strings from binutils" \
    --afl_subject ${SUBJECTS_DIR}/binutils-gdb/binutils/strings \
    --agent_subject ${HYLLFUZZ_DIR}/agent/AutoBug/strings.autotrace \
    --source_code_dir ${SUBJECTS_DIR}/binutils-gdb-ori/ \
    --args="@@" \
    --fuzzer ${HYLLFUZZ_DIR}/afl-fuzz \
    --agent_dir ${HYLLFUZZ_DIR}/agent/

# Run binutils: as-new subject
python3 ${HYLLFUZZ_DIR}/run.py \
    --input_dir ${SUBJECTS_DIR}/binutils-gdb/gas/seeds/ \
    --output_dir ${SUBJECTS_DIR}/binutils-gdb/gas/output/ \
    --subject_name "as-new from binutils" \
    --afl_subject ${SUBJECTS_DIR}/binutils-gdb/gas/as-new \
    --agent_subject ${HYLLFUZZ_DIR}/agent/AutoBug/as-new.autotrace \
    --source_code_dir ${SUBJECTS_DIR}/binutils-gdb-ori/ \
    --args="@@" \
    --fuzzer ${HYLLFUZZ_DIR}/afl-fuzz \
    --agent_dir ${HYLLFUZZ_DIR}/agent/

# Run mujs subject
python3 ${HYLLFUZZ_DIR}/run.py \
    --input_dir ${SUBJECTS_DIR}/mujs/seeds/ \
    --output_dir ${SUBJECTS_DIR}/mujs/output/ \
    --subject_name mujs \
    --afl_subject ${SUBJECTS_DIR}/mujs/build/debug/mujs \
    --agent_subject ${HYLLFUZZ_DIR}/agent/AutoBug/mujs.autotrace \
    --source_code_dir ${SUBJECTS_DIR}/mujs-ori/ \
    --args="@@" \
    --fuzzer ${HYLLFUZZ_DIR}/afl-fuzz \
    --agent_dir ${HYLLFUZZ_DIR}/agent/