#!/bin/bash

HOSTS=("fa24-cs425-7301.cs.illinois.edu"
"fa24-cs425-7302.cs.illinois.edu"
"fa24-cs425-7303.cs.illinois.edu"
"fa24-cs425-7304.cs.illinois.edu"
"fa24-cs425-7305.cs.illinois.edu"
"fa24-cs425-7306.cs.illinois.edu"
"fa24-cs425-7307.cs.illinois.edu"
"fa24-cs425-7308.cs.illinois.edu"
"fa24-cs425-7309.cs.illinois.edu"
"fa24-cs425-7310.cs.illinois.edu")

// enter your username here
USERNAME="abandal2"
CURR_BRANCH=$(git branch --show-current 2>/dev/null)
echo $CURR_BRANCH
REPO_URL="https://gitlab.engr.illinois.edu/abandal2/g73.git"

REPO_DIR="g73"
// enter path to your password file here
PASSWORD_FILE="/Users/adityabandal/password.txt"
// enter path to your gitlab access token here
ACCESS_TOKEN_FILE="/Users/adityabandal/gitlabAccessToken.txt"
GIT_ACCESS_TOKEN=$(cat "$ACCESS_TOKEN_FILE")
REPO_URL="https://cs425:${GIT_ACCESS_TOKEN}@gitlab.engr.illinois.edu/abandal2/g73.git"
REMOTE_COMMANDS="cd ~/g73"
LOGS_REPO="logs"
TEST_LOGS_REPO="test_logs"

// change port number here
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

        
        ## pull demo log files - only needs to be ran once

        # if [ ! -d \"$LOGS_REPO\" ]; then
        #     echo \"Creating logs repo on $HOST...\"
        #     mkdir $LOGS_REPO
        # fi

        # cd $LOGS_REPO
        # wget https://courses.engr.illinois.edu/cs425/fa2024/MPDemos/MP1DemoDataFA24.zip
        # unzip MP1DemoDataFA24.zip
        # cp MP1\ Demo\ Data\ FA22/vm${i}.log .
        # rm -r MP1\ Demo\ Data\ FA22
        # rm MP1DemoDataFA24.zip
        # cd ~

        ## pull git repo
        rm -r $REPO_DIR
        if [ ! -d \"$REPO_DIR\" ]; then
            echo \"Cloning repository on $HOST...\"
            git clone $REPO_URL $REPO_DIR
        fi

        cd $REPO_DIR
        echo \"pulling $HOST...\"
        git checkout $CURR_BRANCH
        # git pull origin main
        cd ~


        # copy test log files host - only needs to be done once

        # if [ ! -d \"$TEST_LOGS_REPO\" ]; then
        #     echo \"Creating test log file repo on $HOST...\"
        #     mkdir $TEST_LOGS_REPO
        # fi


        # cd $TEST_LOGS_REPO
        # rm *
        # cd ~
        # cd $REPO_DIR/test
        # cp test_log${i}.log ../../${TEST_LOGS_REPO}
        # cd ~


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