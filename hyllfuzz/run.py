"""
Script to run both the fuzzer and the agent.
"""

# Pre-requisites:
# - instrument the tested subject with `afl-clang-fast` and `AutoTrace`

# Steps:
# Parameters:
# - input_dir: input directory
# - output_dir: output directory
# - afl_binary: binary path with afl instrumentation
# - agent_binary: binary path with AutoTrace instrumentation
# - source_code_dir: directory of the source code
# - args: arguments to the binary
# - fuzzer: fuzzer path
# - agent: agent path
# Execution:
# 1. start the fuzzer, in parallel,
# 2. start the agent


import argparse
import os
import subprocess
import signal
import sys
from time import sleep

fuzzer_process = None
agent_process = None


class FuzzerWrapper:
    def __init__(self, input_dir, output_dir, subject, args, fuzzer):
        self.input_dir = input_dir
        self.output_dir = output_dir
        self.subject = subject
        self.args = args
        self.fuzzer = fuzzer

    def start(self):
        print("Starting fuzzer ...")
        # execute the command with the arguments without blocking:
        #   fuzzer -M master -i input_dir -o output_dir -- subject args
        global fuzzer_process
        if self.args is None or self.args == "":
            fuzzer_process = subprocess.Popen([self.fuzzer, "-M", "master", "-m", "none", "-i", self.input_dir,
                                               "-o", self.output_dir, "--", self.subject], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        else:
            args_list = self.args.split(" ")
            fuzzer_process = subprocess.Popen([self.fuzzer, "-M", "master", "-m", "none", "-i", self.input_dir,
                                               "-o", self.output_dir, "--", self.subject] + args_list, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


class SlaverWrapper:
    def __init__(self, input_dir, output_dir, subject, args, fuzzer):
        self.input_dir = input_dir
        self.output_dir = output_dir
        self.subject = subject
        self.args = args
        self.fuzzer = fuzzer

    def start(self):
        print("Starting fuzzer ...")
        # execute the command with the arguments without blocking:
        #   fuzzer -M master -i input_dir -o output_dir -- subject args
        global fuzzer_process
        if self.args is None or self.args == "":
            fuzzer_process = subprocess.Popen([self.fuzzer, "-S", "slaver", "-i", self.input_dir,
                                               "-o", self.output_dir, "--", self.subject], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        else:
            args_list = self.args.split(" ")
            fuzzer_process = subprocess.Popen([self.fuzzer, "-S", "slaver", "-i", self.input_dir,
                                               "-o", self.output_dir, "--", self.subject] + args_list, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


class AgentWrapper:
    def __init__(self, output_dir, subject_name, subject_binary, source_code_dir, args, agent_dir):
        self.output_dir = output_dir
        self.subject_name = subject_name
        self.subject_binary = subject_binary
        self.source_code_dir = source_code_dir
        self.args = args
        self.agent_dir = agent_dir

    def start(self):
        # seed queue for the agent
        agent_out_dir = os.path.join(self.output_dir, "agent")
        agent_seed_queue = os.path.join(agent_out_dir, "queue")
        try:
            os.mkdir(agent_out_dir)
        except FileExistsError:
            pass
        try:
            os.mkdir(agent_seed_queue)
        except FileExistsError:
            pass

        # fuzzer related: in default, the output dir for the fuzzer is in `master`
        fuzzer_seed_queue = os.path.join(self.output_dir, "master", "queue")
        fuzzer_stats = os.path.join(self.output_dir, "master", "fuzzer_stats")

        # agent related:
        agent = os.path.join(self.agent_dir, "main.py")
        analyzer = os.path.join(self.agent_dir, "AutoBug", "autobug")

        # execute the command with the arguments without blocking:
        #   python3 agent --fuzzer_seed_queue fuzzer_seed_queue
        #                 --fuzzer_stats fuzzer_stats
        #                 --agent_out_dir agent_out_dir
        #                 --subject subject
        #                 --source_code_dir source_code_dir
        #                 --args args
        #                 --analyzer analyzer
        global agent_process
        if self.args is None or self.args == "":
            command = ["python3", agent, "--fuzzer_seed_queue", fuzzer_seed_queue,
                       "--fuzzer_stats", fuzzer_stats, "--agent_out_dir", agent_out_dir, "--subject_name", self.subject_name,
                       "--subject_binary", self.subject_binary, "--source_code_dir", self.source_code_dir,
                       "--analyzer", analyzer]
        else:
            command = ["python3", agent, "--fuzzer_seed_queue", fuzzer_seed_queue,
                       "--fuzzer_stats", fuzzer_stats, "--agent_out_dir", agent_out_dir, "--subject_name", self.subject_name,
                       "--subject_binary", self.subject_binary, "--source_code_dir", self.source_code_dir,
                       "--args=" + self.args, "--analyzer", analyzer]
        agent_process = subprocess.Popen(command)


def signal_handler(sig, frame):
    global fuzzer_process
    global agent_process

    if fuzzer_process is not None:
        fuzzer_process.terminate()
        fuzzer_process.wait()
    if agent_process is not None:
        agent_process.terminate()
        agent_process.wait()
    print("\nSignal received, stopping the fuzzer and the agent...")
    sys.exit(0)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Hybrid fuzzer")
    parser.add_argument('-i', '--input_dir', required=True,
                        help="Initial seed directory")
    parser.add_argument('-o', '--output_dir', required=True,
                        help="Output directory")
    parser.add_argument('-n', '--subject_name',
                        required=True, help="Name of the subject")
    parser.add_argument('-s', '--afl_subject', required=True,
                        help="Subject binary with AFL instrumentation")
    parser.add_argument('-b', '--agent_subject', required=True,
                        help="Subject binary with agent instrumentation")
    parser.add_argument('-c', '--source_code_dir', required=True,
                        help="Directory of the source code")
    parser.add_argument('-r', '--args', required=False, default=None,
                        help="Arguments to the binary for AFL running")
    parser.add_argument('-f', '--fuzzer', required=True,
                        help="The path to the fuzzer")
    parser.add_argument('-a', '--agent_dir', required=True,
                        help="The path to the agent")
    args = parser.parse_args()

    signal.signal(signal.SIGINT, signal_handler)
    signal.signal(signal.SIGTERM, signal_handler)

    # start the fuzzer
    fuzzer = FuzzerWrapper(args.input_dir, args.output_dir,
                           args.afl_subject, args.args, args.fuzzer)
    fuzzer.start()

    sleep(10)

    # slaver = SlaverWrapper(args.input_dir, args.output_dir,
    #                        args.afl_subject, args.args, args.fuzzer)
    # slaver.start()

    # start the agent
    agent = AgentWrapper(args.output_dir, args.subject_name, args.agent_subject,
                         args.source_code_dir, args.args, args.agent_dir)
    agent.start()

    signal.pause()
