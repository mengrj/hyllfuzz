"""
Common utility functions for the agent.
"""
import os
import subprocess
import globals
import logging
import threading


def retrive_seed(seed_id: int, queue_dir: str) -> str:
    """
    Retrieve the seed based on the seed id.
    """
    seed_label = "id:" + ("%d" % seed_id).rjust(6, "0") + ","
    seed_name = os.popen("ls %s | grep '%s'" %
                         (queue_dir, seed_label)).read().strip()
    seed_path = os.path.join(queue_dir, seed_name)
    return seed_path


def dump_execution_trace(subject: str, args: str, seed_path: str) -> str:
    """
    Dump the execution trace of the seed.
    """
    thread_name = threading.current_thread().name
    dumped_trace = os.path.join(os.getcwd(), f"TRACE_{thread_name}.dump")

    if args is None:
        with open(seed_path, "rb") as f:
            subprocess.run([subject], stdin=f, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, env={**os.environ, "TRACE_DUMP": dumped_trace})
    elif not args.endswith("@@"):
        command = [subject] + args.split()
        with open(seed_path, "rb") as f:
            subprocess.run(command, stdin=f, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, env={**os.environ, "TRACE_DUMP": dumped_trace})
    else:
        args = args[:-2]
        command = [subject] + args.split() + [seed_path]
        subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env={
            **os.environ,  "TRACE_DUMP": dumped_trace})

    logging.debug("Dumped trace to %s" % dumped_trace)
    if not os.path.exists(dumped_trace):
        logging.error("Failed to dump the trace")
        return None
    return dumped_trace
