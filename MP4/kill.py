import os
import signal
#run ps aux before

# Replace 'target_pid' with the PID of the shell process of the terminal you want to kill.
target_pid = 32711  # Example: Replace this with the actual PID.

try:
    print(f"Sending SIGKILL to terminal with PID {target_pid}")
    os.kill(target_pid, signal.SIGKILL)  # Use SIGKILL to forcefully terminate
    time.sleep(1.5)
    print(f"Successfully killed terminal with PID {target_pid}")
except ProcessLookupError:
    print(f"No process found with PID {target_pid}")
except PermissionError:
    print("Permission denied. Try running with elevated privileges (sudo).")