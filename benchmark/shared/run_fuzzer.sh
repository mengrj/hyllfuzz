#!/bin/bash
SUBJECTS=("libxml2" "cjson" "as-new" "cxxfilt" "mujs" "cflow" "jq" "lua" "sqlite3" "php" "curl" "infotocap" "bc" "calc")
SUBJECTS_DIR=/subjects
HYLLFUZZ_DIR=/hyllfuzz

# Function to convert time format to seconds
parse_timeout() {
    local timeout=$1
    local value=$(echo $timeout | sed 's/[smh]//g')
    local unit=$(echo $timeout | sed 's/[0-9]//g')
    
    case $unit in
        s)
            echo $value
            ;;
        m)
            echo $((value * 60))
            ;;
        h)
            echo $((value * 3600))
            ;;
        "")
            echo $value  # If no unit specified, assume seconds
            ;;
        *)
            echo "Error: Invalid time format. Use <number>s, <number>m, or <number>h"
            exit 1
            ;;
    esac
}

# Add command line argument handling
if [ $# -lt 1 ] || [ $# -gt 2 ]; then
    echo "Usage: $0 <subject_name> [timeout]"
    echo "Available subjects: ${SUBJECTS[*]}"
    echo "Timeout format: <number>s, <number>m, or <number>h (e.g., 60s, 5m, 1h)"
    echo "Default timeout: 60s"
    exit 1
fi

SUBJECT="$1"
RAW_TIMEOUT="${2:-60s}"  # Use provided timeout or default to 60s

# Validate subject name
if [[ ! " ${SUBJECTS[@]} " =~ " ${SUBJECT} " ]]; then
    echo "Error: Invalid subject name: $SUBJECT"
    echo "Available subjects: ${SUBJECTS[*]}"
    exit 1
fi

# Convert timeout to seconds
TIMEOUT=$(parse_timeout "$RAW_TIMEOUT")

run_subject() {
    local subject_name=$1
    local input_dir=$2
    local output_dir=$3
    local afl_subject=$4
    local agent_subject=$5
    local source_code_dir=$6
    local args=$7
    local timeout=$8

    echo core > /proc/sys/kernel/core_pattern

    timeout -k 10 ${timeout} python3 ${HYLLFUZZ_DIR}/run.py \
        --input_dir ${input_dir} \
        --output_dir ${output_dir} \
        --subject_name "${subject_name}" \
        --afl_subject ${afl_subject} \
        --agent_subject ${agent_subject} \
        --source_code_dir ${source_code_dir} \
        --args="${args}" \
        --fuzzer ${HYLLFUZZ_DIR}/afl-fuzz \
        --agent_dir ${HYLLFUZZ_DIR}/agent/

    covfile=${output_dir}/coverage.csv
    echo "Time,l_per,l_abs,b_per,b_abs" > $covfile

    case $subject_name in
            libxml2)
                gcda_dir="${SUBJECTS_DIR}/libxml2"
                cmd="${SUBJECTS_DIR}/libxml2/xmllint_gcovr --recover"
            ;;
            cxxfilt)
                gcda_dir="${SUBJECTS_DIR}/binutils-gdb"
                cmd="${SUBJECTS_DIR}/binutils/gcovr/cxxfilt <"
            ;;
            strings|as-new)
                gcda_dir="${SUBJECTS_DIR}/binutils-gdb"
                cmd="${SUBJECTS_DIR}/binutils/gcovr/${subject_name}"
            ;;
            cJSON)
                gcda_dir="${SUBJECTS_DIR}/cJSON"
                cmd="${SUBJECTS_DIR}/cJSON/build_gcovr/cjson_gcovr"
            ;;
            mujs)
                gcda_dir="${SUBJECTS_DIR}/mujs"
                cmd="${SUBJECTS_DIR}/mujs/mujs_gcovr"
            ;;
            cflow)
                gcda_dir="${SUBJECTS_DIR}/cflow-gcovr/"
                cmd="${SUBJECTS_DIR}/bins/gcovr/cflow"
            ;;
            jq)
                gcda_dir="${SUBJECTS_DIR}/jq-gcovr/"
                cmd="${SUBJECTS_DIR}/bins/gcovr/jq ."
            ;;
            lua)
                gcda_dir="${SUBJECTS_DIR}/lua-gcovr/"
                cmd="${SUBJECTS_DIR}/lua-gcovr/lua"
            ;;
            sqlite3)
                gcda_dir="${SUBJECTS_DIR}/sqlite3/gcov/"
                cmd="${SUBJECTS_DIR}/sqlite3/gcov/sqlite3 :memory: <"
            ;;
            php)
                gcda_dir="${SUBJECTS_DIR}/php-gcovr/"
                cmd="/php-bins/gcovr/bin/php"
            ;;
            infotocap)
                gcda_dir="${SUBJECTS_DIR}/ncurses-gcovr/"
                cmd="/ncurses-bins/gcovr/bin/infotocap"
            ;;
            curl)
                gcda_dir="${SUBJECTS_DIR}/curl-gcovr/"
                cmd="/curl-bins/gcovr/curl_fuzzer_http"
            ;;
            bc)
                gcda_dir="${SUBJECTS_DIR}/bc-gcovr/"
                cmd="${SUBJECTS_DIR}/bc-gcovr/bc/bc"
            ;;
            calc)
                gcda_dir="${SUBJECTS_DIR}/calc-gcovr/"
                cmd="${SUBJECTS_DIR}/calc-gcovr/calc <"
            ;;
            *)
                echo "Error: Unknown subject $subject_name"
                exit 1
            ;;
    esac

    cd "$gcda_dir" || exit 1
    gcovr -r . -s -d > /dev/null 2>&1
    
    QUEUE_DIR="${output_dir}/master/queue"
    for seed in $QUEUE_DIR/*; do
        time=$(stat -c %Y "$seed")

        if [[ "$subject_name" == "cxxfilt" || "$subject_name" == "sqlite3" || "$subject_name" == "calc" ]]; then
            eval "$cmd \"$seed\""
        else
            $cmd "$seed" 2>&1 
        fi

        cd $gcda_dir
        cov_data=$(gcovr -r . -s | grep "[lb][a-z]*:")
        l_per=$(echo "$cov_data" | grep lines | cut -d" " -f2 | rev | cut -c2- | rev)
        l_abs=$(echo "$cov_data" | grep lines | cut -d" " -f3 | cut -c2-)
        b_per=$(echo "$cov_data" | grep branch | cut -d" " -f2 | rev | cut -c2- | rev)
        b_abs=$(echo "$cov_data" | grep branch | cut -d" " -f3 | cut -c2-)

        echo "$time,$l_per,$l_abs,$b_per,$b_abs" >> $covfile
    done
    sleep 10m
}

# # # Create directories for the specified subject only
# echo "making: $SUBJECT"
# mkdir -p /fuzzing/$SUBJECT
# mkdir -p /fuzzing/$SUBJECT/input
# mkdir -p /fuzzing/$SUBJECT/output

# cp /fuzzing/seeds/$SUBJECT/* /fuzzing/$SUBJECT/input/

# Run only the specified subject
case $SUBJECT in
    "libxml2")
        run_subject "libxml2" \
            "/fuzzing/input/" \
            "/fuzzing/output/" \
            "${SUBJECTS_DIR}/libxml2/xmllint" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/xmllint.autotrace" \
            "${SUBJECTS_DIR}/libxml2-ori/" \
            "--recover @@" $TIMEOUT
        ;;
    "cjson")
        run_subject "cJSON" \
            "/fuzzing/input/" \
            "/fuzzing/output/" \
            "${SUBJECTS_DIR}/cJSON/afl-build_afl/fuzzing/afl-main" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/afl-main.autotrace" \
            "${SUBJECTS_DIR}/cJSON-ori/" \
            "@@" $TIMEOUT
        ;;
    "cxxfilt")
        run_subject "cxxfilt" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "${SUBJECTS_DIR}/binutils/afl/cxxfilt" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/cxxfilt.autotrace" \
            "${SUBJECTS_DIR}/binutils-gdb-ori/" \
            "" $TIMEOUT
        ;;
    "as-new")
        run_subject "as-new" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "${SUBJECTS_DIR}/binutils/afl/as-new" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/as-new.autotrace" \
            "${SUBJECTS_DIR}/binutils-gdb-ori/" \
            "@@" $TIMEOUT
        ;;
    "mujs")
        run_subject "mujs" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "${SUBJECTS_DIR}/mujs/build_afl/debug/mujs" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/mujs.autotrace" \
            "${SUBJECTS_DIR}/mujs-ori/" \
            "@@" $TIMEOUT
        ;;
    "cflow")
        run_subject "cflow" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "${SUBJECTS_DIR}/bins/afl/cflow" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/cflow.autotrace" \
            "${SUBJECTS_DIR}/cflow-ori/" \
            "@@" $TIMEOUT
        ;;
    "jq")
        run_subject "jq" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "${SUBJECTS_DIR}/bins/afl/jq" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/jq.autotrace" \
            "${SUBJECTS_DIR}/jq-ori/" \
            ". @@" $TIMEOUT
        ;;
    "lua")
        run_subject "lua" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "${SUBJECTS_DIR}/lua/lua" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/lua.autotrace" \
            "${SUBJECTS_DIR}/lua-ori/" \
            "@@" $TIMEOUT
        ;;
    "sqlite3")
        run_subject "sqlite3" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "${SUBJECTS_DIR}/sqlite3/fuzz/sqlite3" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/sqlite3.autotrace" \
            "${SUBJECTS_DIR}/sqlite3/ori/" \
            ":memory:" $TIMEOUT
        ;;
    "php")
        run_subject "php" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "/php-bins/afl/bin/php" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/php.autotrace" \
            "${SUBJECTS_DIR}/php-ori/" \
            "@@" $TIMEOUT
        ;;
    "infotocap")
        run_subject "infotocap" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "/ncurses-bins/afl/bin/infotocap" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/infotocap.autotrace" \
            "${SUBJECTS_DIR}/ncurses-ori/" \
            "@@" $TIMEOUT
        ;;
    "curl")
        run_subject "curl" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "/curl-bins/afl/curl_fuzzer_http" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/curl_fuzzer_http.autotrace" \
            "${SUBJECTS_DIR}/curl/" \
            "-K @@" $TIMEOUT
        ;;
    "bc")
        run_subject "bc" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "/subjects/bc-afl/bc/bc" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/bc.autotrace" \
            "${SUBJECTS_DIR}/bc-ori/" \
            "@@" $TIMEOUT
        ;;
    "calc")
        run_subject "calc" \
            "/fuzzing/input" \
            "/fuzzing/output" \
            "/subjects/calc-afl/calc" \
            "${HYLLFUZZ_DIR}/agent/AutoBug/calc.autotrace" \
            "${SUBJECTS_DIR}/calc-ori/" \
            "" $TIMEOUT
        ;;
esac
