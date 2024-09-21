## CS425 MP1 - Distributed Log Querying

  

Follow these instructions to run the distributed log querier -

  

1. Configure hostnames and port numbers in client.cpp in the `main()` function.
2. Build the client and server program on all machines on your distributed system.
	`make`
3. `server` and `client` executables would be build with g++ compiler
4. Run the servers on all machines using following command, use the same port number as configured in client
	`./server <port number>`
5. Place your log files in `../logs/` directory. Only one file per server is expected.
6. Run following command on any of your machine to query log files from all machines
	`./client grep [options] [pattern]`
	Examples - 
	- `./client grep"ERROR"` ->
	- `./client grep -c "ERROR"` -> number of matching lines
	- `./client grep -n "ERROR"` -> matching lines with line numbers
	- `./client grep -e ".*Exception"` -> for regex matching
The program will query log files present in `../logs/` directory on each server and display number of lines matching per file and a combined result as well.  The standard output will only show number of lines per file and total, actual lines would be stored in a file called `grep_output.txt`

Alternatively, to run servers on all machines all at once run `bash init.sh`. Make sure to follow instruction and change paths to secret tokens and passwords in the script. You can also configure port number for server in the file.

To run unit tests, build client on any of the machien using `make` and run `bash unit-test`. Verify that the results retruned by distributed program is the same as expected. Test log files are present in `./test` directory. The directory also has script to generate random log files. Acknowledgement - we have taken help from code LLMs for writing python script for generating random log files, since that was auxillary task for this assignment.