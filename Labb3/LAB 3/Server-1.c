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
int makeSocket(unsigned short int port);
int threeWayHandshake(int sock, struct sockaddr_in* clientName);
unsigned short calculateChecksum(const char* data, size_t dataSize);
void handleClientPackets(int sock, struct sockaddr_in* clientName);
void teardown(int sock, struct sockaddr_in* clientName);



int main(int argc, char* argv[])
{
	Packet packet;
	int sock;
	int clientSocket;
	int i;
	fd_set activeFdSet, readFdSet; /* Used by select */
	struct sockaddr_in clientName;
	socklen_t size;


	/* Create a socket and set it up to accept connections */
	sock = makeSocket(PORT);
	printf("Waiting for a Client\n");
	fflush(stdout);
	if (threeWayHandshake(sock, &clientName) == 0)
	{
		printf("three way handshake failed");
		fflush(stdout);
		close(sock);
	}
	else
	{
		printf("ACK received, Ready to recieve packets\n");
		fflush(stdout);

		handleClientPackets(sock, &clientName);
		teardown(sock, &clientName);

	}
	return 0;
}


int makeSocket(unsigned short int port)
{
	int sock;
	struct sockaddr_in name;


	sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock < 0) {
		perror("Could not create a socket\n");
		exit(EXIT_FAILURE);
	}

	name.sin_family = AF_INET;
	name.sin_port = htons(port);
	name.sin_addr.s_addr = htonl(INADDR_ANY);
	if (bind(sock, (struct sockaddr*)&name, sizeof(name)) < 0) {
		perror("Could not bind a name to the socket\n");
		close(sock);
		exit(EXIT_FAILURE);
	}
	return (sock);
}


int threeWayHandshake(int sock, struct sockaddr_in* clientName)
{
	Packet packet;
	socklen_t clientLen = sizeof(struct sockaddr_in);
	//Receive SYN
	if (recvfrom(sock, &packet, sizeof(packet), 0, (struct sockaddr*)clientName, &clientLen) < 0)
	{
		perror("recv faileed");
		fflush(stdout);
		return 0;
	}

	if (packet.seqNum == 1 && packet.ackNum == 0)
	{
		printf("Recieved SYN and window size: %d\nSending SYN and ACK\n", packet.windowSize);
		fflush(stdout);
		packet.ackNum = 1;
		packet.seqNum = 2;
		if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr*)clientName, clientLen) < 0)
		{
			perror("send failed");
			return 0;
		}
		printf("SYN and ACK sent\n");
		fflush(stdout);
	}

	//Wait for Ack
	struct timeval timeout;
	timeout.tv_sec = 5;  
	timeout.tv_usec = 0;

	fd_set readfds;
	FD_ZERO(&readfds);
	FD_SET(sock, &readfds);

	int ready = select(sock + 1, &readfds, NULL, NULL, &timeout);
	if (ready < 0)
	{
		perror("Select error");
		return 0;
	}

	//NO respons from client
	else if (ready == 0)
	{
		// Timeout occurred
		printf("Timeout: No response from client\n");

		printf("Didnt receive ACK\n");
		fflush(stdout);
		return 0;
	}
	else
	{
		if (recvfrom(sock, &packet, sizeof(packet), 0, (struct sockaddr*)clientName, &clientLen) < 0)
		{
			perror("recv faileed");
			return 0;
		}
		if (packet.seqNum == 3 && packet.ackNum == 2)
		{
			return 1;
		}
	}

	return 0;
}


// Caluate Checskum 
unsigned short calculateChecksum(const char* data, size_t dataSize) {
	unsigned short checksum = 0;
	for (size_t i = 0; i < dataSize; i++) {
		checksum += (unsigned char)data[i]; 
	}
	return checksum;
}


//To handele packet / data server
void handleClientPackets(int sock, struct sockaddr_in* clientName)
{
	Packet receivedPacket;
	Packet packet;
	socklen_t clientLen = sizeof(struct sockaddr_in);
	packet.close = 0;


	
	int nextExpectedSeqNum = 0;


	//**************************
	char receivedData[50];  
	int dataIndex = 0;

	//variables to try sliding window
	int testTimeout = 5;
	int testChecksum = 15;
	int testOutoforder = 19;
	


	while (1)
	{
		// Receive packet from client
		if (recvfrom(sock, &receivedPacket, sizeof(Packet), 0, (struct sockaddr*)clientName, &clientLen) < 0)
		{
			perror("Receive failed");
			break;
		}
		if (receivedPacket.close == 1)
		{
			return;
		}
		
		unsigned short receivedChecksum = calculateChecksum(receivedPacket.data, strlen(receivedPacket.data));


	

		if (receivedPacket.seqNum == testOutoforder && receivedPacket.messgefromServer == 100)
		{
			printf("Test Out of order\n##############################################\n");
			fflush(stdout);
			receivedPacket.seqNum = 10;
			testOutoforder = -1;

		}

	

		if (receivedPacket.seqNum == nextExpectedSeqNum )

		{
			// Calculate checksum of received data
			

			printf("> Incoming message: FrequencyNumber=%d, Data=%s\n", receivedPacket.seqNum, receivedPacket.data);

			if (receivedPacket.seqNum == testChecksum && receivedPacket.messgefromServer == 100)
			{

				printf("*Test* if Checksum miss match\n");
				printf("**********************************************\n");
				receivedChecksum = receivedChecksum + 1;
				testChecksum = -1;
				
			}

			// Verify checksum sent by the client
			if (receivedPacket.checksum != receivedChecksum)
			{
				printf("Checksum mismatch - Data corrupted!\n Resend data\n");
				
				Packet response;
				response.ackNum = receivedPacket.seqNum;
				response.messgefromServer = -1;
				nextExpectedSeqNum--;

				if (sendto(sock, &response, sizeof(Packet), 0, (struct sockaddr*)clientName, clientLen) < 0)
				{
					perror("Send failed");
					break;
				}

			}

			else {
				// Checksum matches - send ACK
				Packet response;

				//*************************************************************
				//Try slidingwindow if working 


				// FÖR TESTA FEL så receivedPacket.messgefromServer == 100, då går det i "fel array"

				if (receivedPacket.seqNum == testTimeout && receivedPacket.messgefromServer == 100)
				{
					testTimeout = -1;
					printf("*Test* time out funktion i Slidinwindo client, Press enter to continu\n");
					printf("**********************************************\n");
					getchar();

					
					while (recvfrom(sock, &receivedPacket, sizeof(Packet), MSG_DONTWAIT, (struct sockaddr*)clientName, &clientLen) > 0) {

					}


				}

				response.ackNum = receivedPacket.seqNum;
				response.messgefromServer = 1;  // No error
				printf("Send ACK %d to client\n", response.ackNum);
				if (sendto(sock, &response, sizeof(Packet), 0, (struct sockaddr*)clientName, clientLen) < 0)
				{
					perror("Send failed");
					break;
				}

				///***********************
			//To save alla data that recive in array. 
				if (dataIndex < sizeof(receivedData) - 1) {
					receivedData[dataIndex] = receivedPacket.data[0];
					dataIndex++;
					receivedData[dataIndex] = '\0';
				}


				printf("All received data: %s\n", receivedData);


			}

			
			
			nextExpectedSeqNum++;

		}

		
		else {

			printf("Out of order packet, Expected:%d\n", nextExpectedSeqNum);

			Packet response;
			response.ackNum = nextExpectedSeqNum;
			response.messgefromServer = -2;  
			printf("Send NACK %d to client\n", response.ackNum);
			if (sendto(sock, &response, sizeof(Packet), 0, (struct sockaddr*)clientName, clientLen) < 0)
			{
				perror("Send failed");
				break;
			}

		}
		
	}

	
	


}
void teardown(int sock, struct sockaddr_in* clientName)
{
	printf("**************************************************************\n");
	printf("Start teardown\n");
	Packet packet;
	socklen_t clientLen = sizeof(struct sockaddr_in);

	//Receiving FIN from client
	if (recvfrom(sock, &packet, sizeof(packet), 0, (struct sockaddr*)clientName, &clientLen) < 0)
	{
		perror("Receive FIN faileed");
		fflush(stdout);
		return;
	}
	printf("Request for closing the connection was received\n");
	printf("Sending ACK to the client\n");
	fflush(stdout);
	//Sending ACK to the client
	packet.ackNum = packet.seqNum;
	if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr*)clientName, clientLen) < 0)
	{
		perror("sending ACK failed");
		return;
	}
	printf("ACK was sent to the client\nSending FIN to the client\n");
	fflush(stdout);
	//Sending FIN to the client
	packet.seqNum = packet.ackNum + 1;
	if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr*)clientName, clientLen) < 0)
	{
		perror("Sending FIN failed");
		return;
	}
	printf("FIN was sent to the client\nWaiting for the last ACK from the client\n");
	fflush(stdout);


	//**************************************************************//
	// Set up timeout for receiving the last ACK
	struct timeval timeout;
	timeout.tv_sec = 5;  // Timeout value in seconds
	timeout.tv_usec = 0;

	fd_set readfds;
	FD_ZERO(&readfds);
	FD_SET(sock, &readfds);

	// Wait for the last ACK or timeout


	int ready = select(sock + 1, &readfds, NULL, NULL, &timeout);
	if (ready < 0)
	{
		perror("Select error");
		return;
	}

	//NO respons from client
	else if (ready == 0)
	{
		// Timeout occurred
		printf("Timeout: No response from client\n");

		printf("Didnt receive last ACK\n");
		fflush(stdout);
		return;

	}

	//Get responds from server 
	else
	{


		if (recvfrom(sock, &packet, sizeof(packet), 0, (struct sockaddr*)clientName, &clientLen) < 0)
		{
			perror("Receive ACK faileed");
			fflush(stdout);
			return;
		}
		if (packet.ackNum == packet.seqNum - 1)
		{
			close(sock);
			printf("Connection was closed\n");
			fflush(stdout);
		}
		return;
	}
}