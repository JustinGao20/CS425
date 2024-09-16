#!/usr/bin/python3
import subprocess
import random
import string
import os
def generate_random_log(num_lines=10000):
    log_content = []
    for _ in range(num_lines):
        timestamp = f"{random.randint(2021, 2024)}-{random.randint(1, 12):02}-{random.randint(1, 31):02} " \
                    f"{random.randint(0, 23):02}:{random.randint(0, 59):02}:{random.randint(0, 59):02}"
        log_level = random.choice(["INFO", "WARNING", "ERROR", "DEBUG"])
        message = ''.join(random.choices(string.ascii_uppercase + string.digits, k=10))
        log_entry = f"{timestamp} [{log_level}] Message: {message}"
        log_content.append(log_entry)
    return '\n'.join(log_content)
    
def run_client_grep(pattern):
    client_grep_command = ["./client", "grep", pattern]
    try:
        result = subprocess.run(client_grep_command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        if result.returncode != 0:
            print(f"Error running './client grep': {result.stderr}")
            return None
        else:
            return result.stdout
    except Exception as e:
        print(f"Unexpected error: {e}")
        return None
    
def run_local_grep(vm_number, pattern):
    local_log_file = f"vm{vm_number}.log"
    local_grep_command = ["grep", pattern, local_log_file]
    output_file = f"test_log{vm_number}.output"
    try:
        result = subprocess.run(local_grep_command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        if result.returncode == 0:
            grep_output = result.stdout
            matching_lines = grep_output.splitlines()
            total_lines = len(matching_lines)
            with open(output_file, 'w') as file:
                file.write(grep_output)
                file.write(f"Total Matching Lines: {total_lines} File Name: {local_log_file}")
            print(f"Grep result for VM{vm_number} saved to {output_file}")
        else:
            print(f"Error running 'grep' on local vm{vm_number}.log: {result.stderr}")
            return ""
    except Exception as e:
        print(f"Unexpected error: {e}")
        return ""

def compare_grep_output(vm_number):
    test_log_file = f"test_log{vm_number}.output"
    client_log_file = f"VM{vm_number}.output"
    try:
        with open(test_log_file, 'r') as test_log:
            test_output = test_log.read()
        with open(client_log_file, 'r') as client_log:
            client_output = client_log.read()
        if test_output == client_output:
            print(f"Test passed for VM{vm_number}. The outputs match.")
        else:
            print(f"Test failed for VM{vm_number}! The outputs do not match.")
            print(f"Client grep result from VM{vm_number}.output:\n{client_output}")
            print(f"Local grep result from test_log{vm_number}.output:\n{test_output}")
            return False
    except FileNotFoundError as e:
        print(f"File not found error: {e}")
        return False
    except Exception as e:
        print(f"Unexpected error: {e}")
        return False
    return True

def test_grep(pattern):
    passed = True
    directory = "test_data"
    if not os.path.exists(directory):
        os.makedirs(directory)
    for i in range(1, 11):
        vm_log_file = f"{directory}/vm{i}_test.log"
        log_content = generate_random_log(num_lines=10000)
        try:
            with open(vm_log_file, 'w') as log_file:
                log_file.write(log_content)
            print(f"Generated log for VM{i} at {vm_log_file}")
        except Exception as e:
            print(f"Error generating log for VM{i}: {e}")
            
    run_client_grep(pattern)
    for i in range(1, 11):
        print(f"Running grep test for VM{i}...")
        try:
            with open(f"VM{i}.output", 'r') as f:
                client_grep_result = f.read()
        except FileNotFoundError as e:
            print(f"Output file for VM{i} not found: {e}")
            passed = False
            continue
        run_local_grep(i, pattern)
    for i in range(1, 11):
        print(f"Comparing outputs for VM{i}...")
        if not compare_grep_output(i):
            passed = False
    if passed:
        print("All tests passed!")
    else:
        print("Some tests failed!")
    return passed

if __name__ == "__main__":
    pattern = "martin"
    if test_grep(pattern):
        print("All tests passed!")
    else:
        print("Some tests failed!")
