/*************************************************************************************************************
 * Mikael Peimer  mpr22002
 * Rasmus Anduri rai23005
 * DVA218 Datakommunikation LAB3.B
 * The client connects to a server , ThreeWayHandshake
 * SedningWindow protocol
 * Disconcet from server
**************************************************************************************************************/


#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

#define PORT 5555
#define hostNameLength 50

typedef struct
{
	int seqNum;
	int ackNum;
	unsigned short checksum;
	int windowSize;
	char data[1000];
	int messgefromServer;
	int close;
} Packet;


//Funktion in program
void initSocketAddress(struct sockaddr_in* name, char* hostName, unsigned short int port);
int threeWayHandshake(int sock, struct sockaddr_in* serverName);
void teardown(int sock, struct sockaddr_in* serverName);
unsigned short calculateChecksum(const char* data, size_t dataSize);
void slidingwindow(int sock, Packet* array, int size, struct sockaddr_in* serverName);
void SendDataToServer(int sock, const void* data, size_t dataSize, struct sockaddr_in* destAddr, socklen_t addrLen);
Packet readAnswerFromServer(int sock);



int main(int argc, char* argv[]) {
	int sock;
	int testProgram = 0;
	struct sockaddr_in serverName;
	char hostName[hostNameLength];

	if (argc < 2) {
		fprintf(stderr, "Usage: %s [host name]\n", argv[0]);
		exit(EXIT_FAILURE);
	}
	else {
		strncpy(hostName, argv[1], hostNameLength);
		hostName[hostNameLength - 1] = '\0';
	}

	sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock < 0) {
		perror("Could not create a socket");
		exit(EXIT_FAILURE);
	}

	initSocketAddress(&serverName, hostName, PORT);


	if (threeWayHandshake(sock, &serverName) == 0) {
		printf("Three way handshake failed\n");
		close(sock);
		exit(EXIT_FAILURE);
	}
	else {
		printf("Ready to send packets\n");
	}


	do {
		//Test sliding window
		printf("\n*******************************************************************************\n");
		printf("Do you wish to try slidingwindow\n");
		printf("Press 1 and enter for slidingwindow\n");
		printf("Press 2 and enter for slidingwindow with error\n");

		scanf("%d", &testProgram);

		if (testProgram == 1) {


			// Make a array for testing sliding window
			printf("Make a data to send to server\n");

			int numObjects = 26;
			Packet dataToSend[numObjects];

			// Fill array with data 
			for (int i = 0; i < numObjects; i++) {
				dataToSend[i].seqNum = i;
				dataToSend[i].data[0] = 'a' + i;
				dataToSend[i].data[1] = '\0';




			}
			slidingwindow(sock, dataToSend, numObjects, &serverName);
			teardown(sock, &serverName);
			break;
		}

		if (testProgram == 2)
		{
			// Make a array for testing sliding window
			printf("Make a data to send to server\n");

			int numObjects = 26;
			Packet dataToSend[numObjects];

			// Fill array with data 
			for (int i = 0; i < numObjects; i++) {
				dataToSend[i].seqNum = i;
				dataToSend[i].messgefromServer = 100;
				dataToSend[i].data[0] = 'a' + i;
				dataToSend[i].data[1] = '\0';

			}


			slidingwindow(sock, dataToSend, numObjects, &serverName);
			teardown(sock, &serverName);
			break;


		}


	} while (testProgram != 1);

	return 0;
}

void initSocketAddress(struct sockaddr_in* name, char* hostName, unsigned short int port) {
	struct hostent* hostInfo;
	name->sin_family = AF_INET;
	name->sin_port = htons(port);
	hostInfo = gethostbyname(hostName);
	if (hostInfo == NULL) {
		fprintf(stderr, "initSocketAddress - Unknown host %s\n", hostName);
		exit(EXIT_FAILURE);
	}
	name->sin_addr = *(struct in_addr*)hostInfo->h_addr;
}

//Connect, ThreeWayHandshake 
int threeWayHandshake(int sock, struct sockaddr_in* serverName) {
	Packet packet;
	socklen_t serverLen = sizeof(struct sockaddr_in);

	packet.seqNum = 1;
	packet.ackNum = 0;
	packet.windowSize = 10;
	if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr*)serverName, serverLen) < 0) {
		perror("Failed to send SYN");
		return 0;
	}
	printf("SYN sent\n");
	//Timer
	struct timeval timeout;
	timeout.tv_sec = 5;  // Timeout value in seconds
	timeout.tv_usec = 0;

	fd_set readfds;
	FD_ZERO(&readfds);
	FD_SET(sock, &readfds);

	// Wait for SYN and ACK
	int ready = select(sock + 1, &readfds, NULL, NULL, &timeout);
	if (ready < 0)
	{
		perror("Select error");
		return 0;
	}

	//NO respons from server
	else if (ready == 0)
	{
		// Timeout occurred
		printf("Timeout: No response from server\n");

		printf("Didnt receive SYN and ACK\n");
		fflush(stdout);
		return 0;

	}
	else
	{
		if (recvfrom(sock, &packet, sizeof(Packet), 0, NULL, NULL) < 0) {
			perror("Failed to receive SYN and ACK");
			return 0;
		}
		if (packet.ackNum == 1 && packet.seqNum == 2) {
			printf("SYN and ACK received\n");

			packet.seqNum = 3;
			packet.ackNum = 2;
			if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr*)serverName, serverLen) < 0) {
				perror("Failed to send ACK");
				return 0;
			}
			printf("ACK sent\n");
			return 1;
		}
	}

	return 0;
}


//Calculate checksumman
unsigned short calculateChecksum(const char* data, size_t dataSize) {
	unsigned short checksum = 0;
	for (size_t i = 0; i < dataSize; i++) {
		checksum += (unsigned char)data[i];
	}
	return checksum;
}

//Seding data server 
void SendDataToServer(int sock, const void* data, size_t dataSize, struct sockaddr_in* destAddr, socklen_t addrLen) {

	int nOfBytes = sendto(sock, data, dataSize, 0, (struct sockaddr*)destAddr, addrLen);
	if (nOfBytes < 0) {
		perror("SendDataToServer - Could not send data\n");
		exit(EXIT_FAILURE);
	}
}

//Read answer from server
Packet readAnswerFromServer(int sock) {
	Packet receivedData;
	socklen_t addrLen = sizeof(struct sockaddr_in);
	int nOfBytes = recvfrom(sock, &receivedData, sizeof(Packet), 0, NULL, &addrLen);
	if (nOfBytes < 0) {
		perror("Could not receive data from server\n");
		exit(EXIT_FAILURE);
	}
	return receivedData;
}

//Slidingwindow
void slidingwindow(int sock, Packet* array, int size, struct sockaddr_in* serverName) {
	int packet_to_send = 0;
	int windowsize = 10;
	int total_packets_to_send = size;
	int ack_to_expected = 0;
	int i = 0;
	int selectResult;
	Packet response;
	struct sockaddr_in serverAddr;
	Packet packet;
	packet.close = 0;



	socklen_t addrLen = sizeof(serverAddr);
	printf("Start sliding window\n");

	//Send data to all is send
	while (ack_to_expected < total_packets_to_send) {
		fd_set readfds;
		FD_ZERO(&readfds);
		FD_SET(sock, &readfds);


		struct timeval timeout;
		timeout.tv_sec = 3;
		timeout.tv_usec = 0;

		// Seding max windowsize. 
		while (i < windowsize && packet_to_send < total_packets_to_send) {
			printf("Sending Packet: %d Data: %s\n", packet_to_send, array[packet_to_send].data);



			unsigned short checksum = calculateChecksum(array[packet_to_send].data, strlen(array[packet_to_send].data));
			array[packet_to_send].checksum = checksum;

			SendDataToServer(sock, &array[packet_to_send], sizeof(Packet), serverName, sizeof(struct sockaddr_in));

			packet_to_send++;
			i++;

			
		}

		// Time out for sending data 
		selectResult = select(sock + 1, &readfds, NULL, NULL, &timeout);
		if (selectResult < 0) {
			perror("select failed\n");
			exit(EXIT_FAILURE);
		}
		else if (selectResult == 0) {
			printf("Timeout: No ACK received, resending data starting from %d\n", ack_to_expected);
			packet_to_send = ack_to_expected;
			i--;
			continue;
		}

		//Read data from server
		if (FD_ISSET(sock, &readfds)) {
			response = readAnswerFromServer(sock);

			// If any go wrongs from server
			switch (response.messgefromServer) {
			case 1:
				printf("Received ACK: %d\n", response.ackNum);
				if (response.ackNum == ack_to_expected)
				{
					ack_to_expected++;
					i--;

				}
				else {
					printf("**********************************************\n");
					printf("Received wrong ACK, resending data starting from %d\n", ack_to_expected);
					packet_to_send = ack_to_expected;
					i--;
				}
				break;

			case -1:
				printf("**********************************************\n");
				printf("Wrong Checksum, resending data starting from %d\n", ack_to_expected);
				packet_to_send = ack_to_expected;
				i--;
				break;
			case -2:
				printf("**********************************************\n");
				printf("Packet of order, resending data starting from %d\n", ack_to_expected);
				packet_to_send = ack_to_expected;
				i--;

			default:
				// Handle other cases here
				break;
			}
		}
	}

	printf("End of sliding window\n");
	printf("*******************************************************************************\n");

	//Starta tear down 
	packet.close = 1;
	SendDataToServer(sock, &packet, sizeof(Packet), serverName, sizeof(struct sockaddr_in));
}

//Disconcet from server

void teardown(int sock, struct sockaddr_in* serverName)
{
	Packet packet;
	socklen_t serverLen = sizeof(struct sockaddr_in);

	packet.seqNum = 4;
	packet.ackNum = 0;

	//Sending FIN
	if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr*)serverName, serverLen) < 0)
	{
		perror("Failed to send FIN");
		return;
	}
	printf("FIN for teardown sent\n");
	fflush(stdout);



	//Waiting for ACK

  //Timer
	struct timeval timeout;
	timeout.tv_sec = 5;  // Timeout value in seconds
	timeout.tv_usec = 0;

	fd_set readfds;
	FD_ZERO(&readfds);
	FD_SET(sock, &readfds);

	// Wait for ACK
	int ready = select(sock + 1, &readfds, NULL, NULL, &timeout);
	if (ready < 0)
	{
		perror("Select error");
		return;
	}

	//NO respons from server
	else if (ready == 0)
	{
		// Timeout occurred
		printf("Timeout: No response from server\n");

		printf("Didnt receive ACK\n");
		fflush(stdout);
		return;

	}
	else
	{
		if (recvfrom(sock, &packet, sizeof(Packet), 0, NULL, NULL) < 0) {
			perror("Failed to receive ACK");
			return;
		}

		if (packet.ackNum == 4)
		{
			printf("ACK received from the server\n");
			fflush(stdout);
		}

	}
	//Waiting for FIN
	ready = select(sock + 1, &readfds, NULL, NULL, &timeout);
	if (ready < 0)
	{
		perror("Select error");
		return;
	}

	//NO respons from server
	else if (ready == 0)
	{
		// Timeout occurred
		printf("Timeout: No response from server\n");

		printf("Didnt receive FIN\n");
		fflush(stdout);
		return;

	}
	else
	{
		if (recvfrom(sock, &packet, sizeof(Packet), 0, NULL, NULL) < 0) {
			perror("Failed to receive FIN");
			return;
		}
		if (packet.seqNum == 5)
		{
			printf("FIN received from the server\n");
			fflush(stdout);
			packet.ackNum = 5;
			packet.seqNum = 6;
			//Sending last ACK and closing the socket
			if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr*)serverName, serverLen) < 0)
			{
				perror("Failed to send ACK");
				return;
			}
			printf("Last ACK sent to the server\n");
			fflush(stdout);
		}
	}
	//Start timeout
	ready = select(sock + 1, &readfds, NULL, NULL, &timeout);
	if (ready < 0)
	{
		perror("Select error");
		return;
	}

	//NO respons from server
	else if (ready == 0)
	{
		// Timeout occurred
		printf("Timeout: No response from server\nClosing connection\n");
		close(sock);
		printf("Connection was closed\n");
		fflush(stdout);
		return;

	}
	else
	{

		printf("Failed to disconnect\n");
		fflush(stdout);
	}

	return;
}