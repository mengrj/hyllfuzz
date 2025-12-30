#!/bin/bash
# Check arguments
if [ $# -ne 3 ]; then
    echo "Usage: $0 <instances_per_subject> <duration> <subject>"
    echo "Example: $0 15 24h libxml2"
    echo "Duration format: <number>s|m|h (e.g., 60s, 5m, 24h)"
    exit 1
fi
INSTANCES_PER_SUBJECT=$1
DURATION=$2
SUBJECTS=("$3")
DATE_TAG=$(date +"%Y%m%d%H%M%S")
OPENAI_API_KEY=${OPENAI_API_KEY:-"your_default_api_key_here"}

mkdir -p "shared/results/evaluation_${DATE_TAG}"

launch_subject_containers() {
    local subject=$1
    local instances=$2
    local duration=$3

    echo "Launching $instances instances of $subject..."

    mkdir -p "shared/results/evaluation_${DATE_TAG}/$subject"

    for i in $(seq 1 $instances); do
        instance_dir="shared/results/evaluation_${DATE_TAG}/$subject/${subject}_hyllfuzz_instance_$i"
        mkdir -p "$instance_dir/input"
        mkdir -p "$instance_dir/output"
        chmod -R 755 "$PWD/$instance_dir"
        container_name="${subject}_hyllfuzz_instance_${i}"

        # Remove container if it already exists
        # docker rm -f "$container_name" 2>/dev/null

        cp "shared/seeds/$subject/"* "$instance_dir/input/" 2>/dev/null || echo "No seeds found for $subject"
        cp "shared/run_fuzzer.sh" "$instance_dir"

        echo "Starting container for $subject instance $i..."
        docker run -d \
            --privileged \
            -v "$PWD/$instance_dir:/fuzzing" \
            --ulimit core=0 \
            --name "$container_name" \
            agent-"${subject}" \
            /bin/bash -c "export OPENAI_API_KEY=${OPENAI_API_KEY} && /fuzzing/run_fuzzer.sh $subject $duration > /fuzzing/fuzzer.log 2>&1"

        echo "Started $container_name"
    done
}
# Launch containers for each subject
for subject in "${SUBJECTS[@]}"; do
    launch_subject_containers "$subject" "$INSTANCES_PER_SUBJECT" "$DURATION"
done

echo "Results will be in: shared/results/evaluation_${DATE_TAG}"
