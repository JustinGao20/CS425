build:
	g++ -Wall src/grep_server.cpp -o server
	g++ -Wall src/grep_client.cpp -o client
	g++ -o node src/node.cpp src/UDP_sender.cpp
clean:
	rm client server node *.log
