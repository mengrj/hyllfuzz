#!/bin/bash

#export NO_CACHE="--no-cache"
# export MAKE_OPT="-j4"
export BENCHMARK=${BENCHMARK:-$(pwd)}      # Path to benchmark directory
export HYLLFUZZ_DIR=${BENCHMARK}/hyllfuzz  # hyllfuzz is put into the benchmark directory by default

# Function to build a single subject
build_subject() {
    local subject=$1
    echo "Building hyllfuzz-${subject}..."
    
    # Verify the subject directory exists
    if [ ! -d "$BENCHMARK/$subject" ]; then
        echo "Error: Subject directory '$subject' not found in $BENCHMARK"
        return 1
    fi
    
    # Build from BENCHMARK directory using -f to specify Dockerfile
    docker build -f "$BENCHMARK/$subject/Dockerfile" \
        -t "hyllfuzz-${subject}" \
        --build-arg MAKE_OPT="$MAKE_OPT" \
        --build-arg HYLLFUZZ_HOST_DIR="$HYLLFUZZ_DIR" \
        --build-arg SEED_DIR="$BENCHMARK/shared/seeds/$subject" \
        $NO_CACHE \
        "$BENCHMARK"  # Use BENCHMARK as build context
}

# Valid subjects list
valid_subjects=("cjson" "cxxfilt" "libxml2" "mujs" "as-new" "cflow" "jq" "lua" "sqlite3" "php" "curl" "infotocap" "bc" "calc")

# Function to validate subject
is_valid_subject() {
    local subject=$1
    for valid_subject in "${valid_subjects[@]}"; do
        if [ "$subject" = "$valid_subject" ]; then
            return 0
        fi
    done
    return 1
}

# Print usage
usage() {
    echo "Usage: $0 [subject]"
    echo "  If subject is not specified, builds all subjects"
    echo "  Valid subjects: ${valid_subjects[*]}"
    echo "Examples:"
    echo "  $0           # builds all subjects"
    echo "  $0 libxml2   # builds only libxml2"
}

# Main logic
if [ $# -gt 1 ]; then
    usage
    exit 1
fi

if [ $# -eq 1 ]; then
    # Check if help is requested
    if [ "$1" = "-h" ] || [ "$1" = "--help" ]; then
        usage
        exit 0
    fi
    
    # Build specific subject
    if is_valid_subject "$1"; then
        build_subject "$1"
    else
        echo "Error: Invalid subject '$1'"
        echo "Valid subjects are: ${valid_subjects[*]}"
        exit 1
    fi
else
    # Build all subjects
    echo "Building all subjects..."
    for subject in "${valid_subjects[@]}"; do
        build_subject "$subject"
        if [ $? -ne 0 ]; then
            echo "Error building $subject"
            exit 1
        fi
    done
    echo "All subjects built successfully"
fi
