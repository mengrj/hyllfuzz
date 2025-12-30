"""
Task to process a single input, including slicing, prompting, and generating new inputs.
"""
import os
import globals
import prompt
import utils
import logging
import subprocess
import time


class Cond_Tracker:
    def __init__(self, analyzer, source_code_dir, subject, args):

        # For tracing and slicing
        self.analyzer = analyzer
        self.source_code_dir = source_code_dir

        # Program related
        self.subject = subject
        self.args = args

    def track_cond(self, dumped_conds: str, seed_id: int):
        """
        Step 2: Maintain condition covered status.
        """
        # open and read each line in the dumped conds
        with open(dumped_conds, "r") as f:
            lines = f.readlines()
            for line in lines:
                # get condition_key, covered_branch, and total_branch
                # format of each line: cond_key [covered_branch]/total_branch
                cond_key, branch_status = line.strip().split(" ")
                covered_branch, total_branch = branch_status.split("/")
                # add the condition value to the cond_status and remove the condition if it is fully covered
                globals.add_cond_value(
                    cond_key, covered_branch, total_branch, seed_id)
                globals.shrink_cond_status(cond_key, total_branch)

        # remove the dumped conds
        os.remove(dumped_conds)

    def dump_cond(self, seed_path: str) -> str:
        """
        Step 1: Dump the execution trace.
        """
        # execute the command with blocking: subject args, and check whether the execution is successful
        dumped_trace = utils.dump_execution_trace(
            self.subject, self.args, seed_path)
        if dumped_trace is None:
            return None

        # dump the conds to the file: BRANCH.dump
        # execute the command: analyzer get-branch source_code_dir dumped_trace_path --output /dev/null
        command = [self.analyzer, "get-branch", self.source_code_dir,
                   dumped_trace, "--output", "/dev/null"]
        result = subprocess.run(
            command, stdout=subprocess.PIPE, stderr=subprocess.PIPE)

        # remove the dumped trace
        os.remove(dumped_trace)

        if result.returncode != 0:
            logging.error("Failed to dump the conds")
            return None

        current_path = os.getcwd()
        dumped_conds = os.path.join(current_path, "BRANCH.dump")
        return dumped_conds

    def analyze_seed_queue(self):
        new_seed_id = int(os.popen("ls %s | wc -l" %
                                   globals.fuzzer_seed_queue).read().strip())
        if new_seed_id == globals.last_checked_seed_id:
            return

        with open(globals.agent_tracker_stats, "a") as f:
            f.write(
                f"{globals.last_checked_seed_id},{new_seed_id},{time.time()}\n")

        for seed_id in range(globals.last_checked_seed_id, new_seed_id):
            seed_path = utils.retrive_seed(seed_id, globals.fuzzer_seed_queue)
            logging.debug("Analyzing seed %s" % seed_path)

            # Step 0: check whether the seed is from the agent
            # check whether the name contains "sync:agent"
            if "sync:agent" in seed_path:
                # get the src id: id:000136,sync:agent,src:000013
                src_id = seed_path.split(",")[2].split(":")[1]
                # get the src seed path
                src_seed_path = utils.retrive_seed(
                    int(src_id), globals.agent_seed_queue)
                # get the cond name from the src seed path: id:000008,<cond name>,6-7-8-2-4-3-1
                cond_name = src_seed_path.split(
                    ",")[1].replace("+", "/")
                reward = 1
                logging.debug(
                    f"Update cond interestingness: {cond_name} with reward: {reward}")
                globals.update_cond_interestingness(cond_name, reward)

            # Step 1: dump the execution trace
            dumped_conds = self.dump_cond(seed_path)
            logging.debug("Dumped conds to %s" % dumped_conds)

            if dumped_conds is None:
                continue

            # Step 2: track the condition in the trace
            self.track_cond(dumped_conds, seed_id)

        if globals.agent_mode != "running":
            globals.print_status()
        globals.set_last_checked_seed_id(new_seed_id)

    def run(self):
        """
        Run the task.
        """
        self.analyze_seed_queue()


class Cond_Solver:
    def __init__(self, analyzer, source_code_dir, subject, args):
        self.analyzer = analyzer
        self.source_code_dir = source_code_dir
        self.subject = subject
        self.args = args

    def collect_trace(self, seed_id: int) -> tuple:
        """
        Construct the trace based on the seed.
        """
        seed = utils.retrive_seed(seed_id, globals.fuzzer_seed_queue)
        logging.debug(f"Retrieved seed: {seed}")
        dumped_trace = utils.dump_execution_trace(
            self.subject, self.args, seed)
        return dumped_trace, seed

    def slice_code(self, execution_trace: str, cond_key: str, branch: list) -> str:
        # execute the command: analyzer branch source_code_dir constructed_trace --output SLICED_CODE.c
        # and get the sliced code in the file of SLICED_CODE.c
        current_path = os.getcwd()
        sliced_code_path = os.path.join(current_path, "SLICED_CODE.c")
        if os.path.exists(sliced_code_path):
            os.remove(sliced_code_path)
        command = [self.analyzer, "flip-branch", self.source_code_dir, execution_trace,
                   "--target", cond_key, "--coverage", str(branch), "--output", sliced_code_path, "--comments", "--window", "10"]
        result = subprocess.run(
            command, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if result.returncode != 0:
            logging.error("Failed to slice the code")
            return None
        return sliced_code_path

    def solve_cond(self, cond_key: str, branch: list, seed_id: int) -> bool:
        """
        Slice trace and prompt the LLM to generate new inputs.
        Return whether the condition is solvable.
        """
        # Step 1: collect the execution trace: OBSERVED_TRACE.dump
        execution_trace, seed_path = self.collect_trace(seed_id)
        # Step 2: slice the code based on the trace and the branch
        start_time = time.time()
        sliced_code_path = self.slice_code(execution_trace, cond_key, branch)
        if sliced_code_path is None:
            return False

        # Step 3: prompt the LLM to generate new inputs

        # cond_key example: /home/ubuntu/hybrid-fuzzing/subjects/binutils-gdb-ori/gas/as.c:1259
        # branch example: [1, 2]
        # solving_target example: as.c:1259,1-2
        # solving_target = cond_key.split(
        #     "/")[-1] + "," + "-".join(map(str, branch))

        # solving_target: replace the slash with semicolon
        solving_target = cond_key.replace(
            "/", "+") + "," + "-".join(map(str, branch))

        res = prompt.generate_input_to_cond(
            sliced_code_path, seed_path, solving_target)
        globals.incre_total_prompting_times()
        cut_time = time.time()
        duration = cut_time - start_time
        with open(globals.agent_solver_stats, "a") as f:
            f.write(
                f"{globals.total_prompting_times},{start_time},{cut_time},{duration},{solving_target},{seed_id},{res}\n")
        return res

    def select_cond(self) -> str:
        """
        Select a condition.
        """
        # Original design: model the conditon selection as a multi-armed bandit problem.
        # However, as there are so many conditions, adjusting the probability for each arm is time-consuming.
        # Therefore, we use a simple random selection for now. We will introduce some smart selection strategies in the future.
        return globals.select_interesting_cond(globals.COND_SELECTION_ALGO.FAVOR)

    def select_seed(self, cond_key: str, excluded_seeds: set) -> tuple:
        """
        Select a seed that covers the condition.
        """
        return globals.select_seed_to_cond(cond_key, excluded_seeds, globals.SEED_SELECTION_ALGO.RANDOM)

    def run(self):
        """
        Run the task.
        """
        # Concrete steps:
        # 1. select an interesting condition from `interesting_conds`
        # 2. select a seed that covers the condition
        # 3. slice the trace to get the input description --> flip the condition by assigning different values
        # 4. prompt the LLM to generate new inputs based on the input description:
        #    - ask the LLM to decide whether it is input-related branch or not
        #       - if yes, generate new inputs
        #       - if no, select another seed that covers the condition to double-check the input description
        #         - after trying several times (i.e., 3 times), if the input description is still not input-related, remove the condition
        # 5. add the new inputs to the seed queue
        # 6. repeat the steps until generating a seed and added into the seed corpus (The point to stop the loop)
        #
        # Note that, in some sense, how to handle the cases the current uncovered branch relies on
        # other execution paths? --delegate the task to the LLM
        # running in the solver directory
        # globals.load_status()

        while True:
            cond = self.select_cond()
            logging.debug(f"Selected condition: {cond}")
            if cond is None:
                # handle the case when there is no interesting condition
                break

            excluded_seeds: set = set()
            selected_seed_counter = 0
            while selected_seed_counter < globals.MAX_SELECTION_TRIES:
                branch, seed_id = self.select_seed(cond, excluded_seeds)
                logging.debug(
                    f"Selected seed: {seed_id} with branch: {branch}")
                if seed_id is None or branch is None:
                    # handle the case when there is no seed that covers the condition
                    break
                excluded_seeds.add(seed_id)
                if self.solve_cond(cond, branch, int(seed_id)):
                    reward = -1
                    globals.update_cond_interestingness(cond, reward)
                    return  # Only solve one condition at a time
                else:
                    selected_seed_counter += 1
                    if selected_seed_counter == globals.MAX_SELECTION_TRIES:
                        globals.shrink_interesting_conds(cond)
                        break
