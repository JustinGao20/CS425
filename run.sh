#!/bin/bash
pkill -f '/home/jiayew3/fa24-cs425/host'  # Kill any running instances
g++ /home/jiayew3/fa24-cs425/host.cpp -o /home/jiayew3/fa24-cs425/host
nohup /home/jiayew3/fa24-cs425/host > /dev/null 2>&1 &  # Run in background
