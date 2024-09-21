#!/bin/bash


RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[0;33m'
BLUE='\033[0;34m'
RESET='\033[0m'  # Reset to default color

test(){

    local pattern="$1"
    echo "Testing for patter => \"${pattern}\""

    # run distributed query
    executable="./client -test grep -c \"$pattern\""  # Path to your executable
    output_client=$($executable)
    
    # run grep on same files locally
    file="./test/*.log"     # The file to search in
    grep_output=$(grep -c "$pattern" $file)


    
    # print output of both programs
    echo "Client output =>"
    echo "$output_client"
    echo "------------------"
    echo "Grep output =>"
    echo "$grep_output"

    # sum number of matching lines from grep output
    total_sum=0
    while IFS= read -r line; do
        number=$(echo "$line" | awk -F':' '{print $2}')
        
        if [[ "$number" =~ ^[0-9]+$ ]]; then
            total_sum=$((total_sum + number))
        else
            echo "Invalid number found: $number"
            exit 1
        fi
    done <<< "$grep_output"

    echo "Total actual line count: $total_sum"

    # extract total number of matching lines from client query
    client_matching_lines=$(echo "$output_client" | tail -n 2 | head -n 1 | awk -F':' '{print $2}')

    # check if both sums are equal
    echo
    echo -e "${YELLOW}Test for pattern = \"${pattern}\"${RESET}"
    echo
    echo -e "${BLUE}Total actual line count: $total_sum"
    echo -e "Total line count from servers: $client_matching_lines${RESET}"
    if [ $client_matching_lines == "$total_sum" ]; then
        echo -e "${GREEN}!!! TEST PASSED !!!${RESET}"
    else
        echo -e "${RED}!!! TEST FAIL !!!${RESET}"
    fi
    echo
}


# test different patterns in test log files
test "This is a frequent pattern"
test "This is an infrequent pattern"
test "This is a rare pattern"
test "This pattern occurs in only some files"
test "This pattern occurs in one file only"
