#!/bin/bash

HOSTS=("fa24-cs425-4701.cs.illinois.edu"
"fa24-cs425-4702.cs.illinois.edu"
"fa24-cs425-4703.cs.illinois.edu"
"fa24-cs425-4704.cs.illinois.edu"
"fa24-cs425-4705.cs.illinois.edu"
"fa24-cs425-4706.cs.illinois.edu"
"fa24-cs425-4707.cs.illinois.edu"
"fa24-cs425-4708.cs.illinois.edu"
"fa24-cs425-4709.cs.illinois.edu"
"fa24-cs425-4710.cs.illinois.edu")

# enter your username here
USERNAME="jiayew3"
CURR_BRANCH=$(git branch --show-current 2>/dev/null)
echo $CURR_BRANCH
REPO_URL="https://gitlab.engr.illinois.edu/jiayew3/fa24-cs425.git"

REPO_DIR="fa24-cs425/MP2"
# enter path to your password file here
PASSWORD_FILE="/home/jiayew3/password.txt"
# enter path to your gitlab access token here
ACCESS_TOKEN_FILE="/home/jiayew3/gitlabAccessToken.txt"
GIT_ACCESS_TOKEN=$(cat "$ACCESS_TOKEN_FILE")
REPO_URL="https://cs425:${GIT_ACCESS_TOKEN}@gitlab.engr.illinois.edu/jiayew3/fa24-cs425.git"
REMOTE_COMMANDS="cd ~/fa24-cs425"
LOGS_REPO="logs"
TEST_LOGS_REPO="test_logs"

# change port number here
PORT=3450
echo $REPO_URL


if [[ -f "$PASSWORD_FILE" ]]; then
    PASSWORD=$(<"$PASSWORD_FILE")
else
    echo "Password file not found!"
    exit 1
fi

i=1

for HOST in "${HOSTS[@]}"
do
    echo "Connecting to $HOST"

    sshpass -p $PASSWORD ssh -o StrictHostKeyChecking=no "$USERNAME@$HOST" bash -c "'
        #pull git repo

        cd $REPO_DIR
        echo \"pulling $HOST...\"
        git checkout $CURR_BRANCH
        git pull origin main
        cd ~

        # copy test log files host - only needs to be done once
        if [ ! -d \"$TEST_LOGS_REPO\" ]; then
            echo \"Creating test log file repo on $HOST...\"
            mkdir $TEST_LOGS_REPO
        fi

        cd $REPO_DIR/test
        cp test_log${i}.log ../../../${TEST_LOGS_REPO}
        cd ~

        # build and run server
        cd $REPO_DIR 
        make
        PID=\$(lsof -t -i:$PORT)
        if [ -z "\$PID" ]; then
            echo "No process found running on port $PORT"
        else
            # Kill the process
            kill -9 \$PID
            echo "Process running on port has been killed"
        fi
        nohup ./server $PORT > server_output.log 2>&1 &
        echo \"Server running\"
        exit
    '"
    if [ $? -eq 0 ]; then
        echo "Commands executed successfully on $HOST."
    else
        echo "Failed to execute commands on $HOST."
    fi

    ((i++))
    echo "---------------------------------"
done