build:
	g++ -Wall src/grep_server.cpp -o server
	g++ -Wall src/grep_client.cpp -o client
	g++ -o node src/main_cli.cpp src/node.cpp src/UDP_sender.cpp src/file_system.cpp -lssl -lcrypto
clean:
	rm client server node *.log
