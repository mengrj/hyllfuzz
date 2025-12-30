"""
Prompt Construction for AFL Agent
"""
import os
import logging
import json
import globals
import ast
from openai import OpenAI

client = OpenAI(api_key=os.getenv("OPENAI_API_KEY"),
                organization=os.getenv("OPENAI_ORG"))

# Tactic-1: We split this task into simper sub-tasks to make it easier to solve.
# Tactic-2: Instruct the model to think before generating the input.
SYSTEM_PROMPT = """You are an expert in concolic testing, working with a variant of concolic execution. In this variant, a new input is generated based on the code sliced from the program and the provided input.

I will provide the sliced code and an input. The provided input can be in valid/broken format. Your task is to generate a new input that satisfies the assertion in the sliced code. The assertion is reached during execution with the provided input but is not satisfied.

Follow these steps to generate the new input: \n
1. Review the sliced code and the provided input. \n
2. Modify the input fields as needed or havoc the whole input to satisfy the assertion.\n
3. Generate a new input that satisfies the assertion. \n

Note that, your task is not to correct the input format, but to generate a new input that satisfies the assertion.
"""


def prepare_prompt(sliced_code_path: str, seed_path: str) -> str:
    """
    Prepare the prompt for the condition.
    """
    # read the seed content from the seed path
    with open(seed_path, "rb") as f:
        seed_content = f.read()
    with open(sliced_code_path, "r") as f:
        sliced_code = f.read()

    # Tactic-3: Format the model answer to make it machine-readable.
    # Write the answer in the format: "No" or "{answer: <Put Generated Input here>}"
    return (
        f"You are testing the program: {globals.program_name}.\n"
        "The following is the sliced code and the provided input. \n"
        "Generate a new input based on the sliced code to satisfy the assertion, and your answer should be the generated input. Please keep the same format with the given input.\n"
        "Write your answer in the consistent format: ```my_answer: <Put your answer here>```.\n\n"
        "The sliced code is as follows:\n"
        f"```{sliced_code}```\n\n"
        "The provided input is as follows:\n"
        f"```{seed_content}```\n\n"
    )


def save_input_to_agent_queue(input_content: bytes, solving_target: str) -> None:
    """
    Save the input to the agent queue.
    """
    input_name = "id:" + \
        ("%d" % globals.current_agent_input_id).rjust(
            6, "0") + "," + solving_target
    input_path = os.path.join(globals.agent_seed_queue, input_name)

    # if input_content is bytes, write it directly
    if isinstance(input_content, bytes):
        with open(input_path, "wb") as f:
            f.write(input_content)
    elif isinstance(input_content, str):
        with open(input_path, "w") as f:
            f.write(input_content)
    else:
        logging.error("Unsupported input type")
        try:
            input_content_str = str(input_content)
        except Exception as e:
            logging.error(f"Failed to convert the input to string: {e}")
            return

        with open(input_path, "w") as f:
            f.write(input_content_str)

    globals.incre_current_agent_input_id()


def generate_input_to_cond(sliced_code_path: str, seed_path: str, solving_target: str) -> bool:
    """
    Generate the input based on the sliced code and the branch.
    """
    prompt = prepare_prompt(sliced_code_path, seed_path)

    messages = [
        {"role": "system", "content": SYSTEM_PROMPT},
        {"role": "user", "content": prompt},
    ]

    if globals.agent_mode != "running":

        # save the messages to the json file for debugging
        messages_path = os.path.join(globals.agent_output_dir, "messages.json")
        with open(messages_path, "w") as f:
            json.dump(messages, f)

        # save the sliced code to the agent queue
        cur_sliced_code = ("%d" % globals.current_agent_input_id).rjust(
            6, "0") + "-" + solving_target + "-" + os.path.basename(seed_path) + ".c"
        cur_sliced_code_path = os.path.join(
            globals.agent_message_queue, cur_sliced_code)
        os.system(f"cp {sliced_code_path} {cur_sliced_code_path}")

    # run each prompt for multiple times
    res_list = []
    for run_times in range(globals.prompting_times):

        if run_times > globals.prompting_times // 2:
            if all(x == res_list[0] for x in res_list):
                return res_list[0]

        try:
            response = client.chat.completions.create(model=globals.openai_model,
                                                      messages=messages,
                                                      temperature=globals.openai_temperature,
                                                      top_p=globals.openai_top_p,
                                                      max_tokens=globals.openai_max_tokens)
            answer = response.choices[0].message.content.strip()
        except Exception as e:
            logging.error(f"Failed to generate the input: {e}")
            res_list.append(False)
            continue

        # Search the part ```answer: <Put Generated Input here>``` from the answer
        # and extract the generated input content if found
        if "```my_answer: " not in answer:
            logging.error("No answer found in the response")
            res_list.append(False)
            continue
        answer = answer.split("```my_answer: ")[1].split("```")[0]
        # answer = eval(answer)
        try:
            answer = ast.literal_eval(answer)
            if isinstance(answer, str):
                answer = bytes(answer, 'utf-8')
        except Exception as e:
            logging.error(f"Failed to evaluate the answer: {e}")

        if answer is None:
            res_list.append(False)
            continue
        save_input_to_agent_queue(answer, solving_target)
        res_list.append(True)

    # return True if most of the prompting results is True
    return sum(res_list) > globals.prompting_times // 2
