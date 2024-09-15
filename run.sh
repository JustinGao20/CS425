#!/bin/bash
pkill -f '/home/jiayew3/fa24-cs425/host'  # Kill any running instances
nohup /home/jiayew3/fa24-cs425/host > /dev/null 2>&1 &  # Run in background
