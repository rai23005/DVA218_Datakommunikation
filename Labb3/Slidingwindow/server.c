/* File: server.c
 * Trying out socket communication between processes using the Internet protocol family.
 */
 /*************************************************************************************************************
  * Mikael Peimer  mpr22002                                                                                   *
  * Rasmus Anduri rai23005                                                                                    *
  * The server waits for a client to connect and when its connected the server recive messages from client.   *
  * The server send answer to a client when it has recived a message,                                         *
  * it also send message to all clients when a new client have been connected.                                *
  *************************************************************************************************************/
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/select.h>

#define PORT 5555
#define MAXMSG 512
#define MAXCLIENTS 10

typedef struct {
    int frequencyNumber;
    char Data[1000];
    unsigned short checksum;
} StruckToSent;

typedef struct {
    int ACK;
    int Error_Message;
} StructToSendClient;

int makeSocket(unsigned short int port) {
    int sock;
    struct sockaddr_in name;

    // Skapa en socket
    sock = socket(PF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("Kunde inte skapa en socket\n");
        exit(EXIT_FAILURE);
    }

    // Bind socket till porten
    name.sin_family = AF_INET;
    name.sin_port = htons(port);
    name.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sock, (struct sockaddr*)&name, sizeof(name)) < 0) {
        perror("Kunde inte binda ett namn till socket\n");
        exit(EXIT_FAILURE);
    }

    return sock;
}

void sendMessageToClient(int fileDescriptor, const char* message) {
    int nOfBytes = write(fileDescriptor, message, strlen(message) + 1);
    if (nOfBytes < 0) {
        perror("sendMessageToClient - Kunde inte skriva data\n");
        exit(EXIT_FAILURE);
    }
}

void sendStructToClient(int fileDescriptor, const void* data, size_t dataSize) {
    int nOfBytes = write(fileDescriptor, data, dataSize);
    if (nOfBytes < 0) {
        perror("sendStructToClient - Kunde inte skicka data\n");
        exit(EXIT_FAILURE);
    }
}

unsigned short calculateChecksum(const char* data, size_t dataSize) {
    unsigned short checksum = 0;
    for (size_t i = 0; i < dataSize; i++) {
        checksum += (unsigned char)data[i];  // Add each byte to checksum
    }
    return checksum;
}



int readMessageFromClient(int fileDescriptor, StruckToSent* receivedData) {
    int nOfBytes = read(fileDescriptor, receivedData, sizeof(StruckToSent));
    if (nOfBytes < 0) {
        perror("Kunde inte läsa data från klienten\n");
        exit(EXIT_FAILURE);
    }
    else if (nOfBytes == 0) {
        // Klienten har kopplat från
        return -1;
    }
    else {
        // Data läst
        printf("> Inkommande meddelande: FrequencyNumber=%d, Data=%s\n", receivedData->frequencyNumber, receivedData->Data);

        // Calculate checksum of received data
        unsigned short receivedChecksum = calculateChecksum(receivedData->Data, sizeof(receivedData->Data));

        // Verify checksum sent by the client
        if (receivedData->checksum != receivedChecksum) {
            printf("Checksum mismatch - Data corrupted!\n");
            // Prepare and send error response to client
            StructToSendClient response;
            response.ACK = receivedData->frequencyNumber;
            response.Error_Message = -1;  // Use appropriate error code
            sendStructToClient(fileDescriptor, &response, sizeof(StructToSendClient));
            return -1;  // Indicate error
        }
        else {
            // Checksum matches - send ACK
            StructToSendClient response;
            response.ACK = receivedData->frequencyNumber;
            response.Error_Message = 1;  // No error
            sendStructToClient(fileDescriptor, &response, sizeof(StructToSendClient));
            return 0;  // Indicate success
        }
    }
}




int main(int argc, char* argv[]) {
    int sock, clientSocket, i;
    int clients[MAXCLIENTS] = { 0 };
    fd_set activeFdSet, readFdSet;
    struct sockaddr_in clientName;
    socklen_t size;

    // Skapa en socket och sätt upp den för att acceptera anslutningar
    sock = makeSocket(PORT);

    // Lyssna på anslutningsförfrågningar från klienter
    if (listen(sock, MAXCLIENTS) < 0) {
        perror("Kunde inte lyssna efter anslutningar\n");
        exit(EXIT_FAILURE);
    }

    // Initialisera uppsättningen med aktiva sockets
    FD_ZERO(&activeFdSet);
    FD_SET(sock, &activeFdSet);

    printf("\n[Väntar på anslutningar...]\n");

    while (1) {
        readFdSet = activeFdSet;

        // Blockera tills indata anländer på en eller flera aktiva sockets
        if (select(FD_SETSIZE, &readFdSet, NULL, NULL, NULL) < 0) {
            perror("Select misslyckades\n");
            exit(EXIT_FAILURE);
        }

        // Betjäna alla sockets med indata som väntar
        for (i = 0; i < FD_SETSIZE; ++i) {
            if (FD_ISSET(i, &readFdSet)) {
                if (i == sock) {
                    // Anslutningsförfrågan på originalsocket
                    size = sizeof(struct sockaddr_in);
                    clientSocket = accept(sock, (struct sockaddr*)&clientName, &size);
                    if (clientSocket < 0) {
                        perror("Kunde inte acceptera anslutning\n");
                        exit(EXIT_FAILURE);
                    }

                    printf("Server: Anslutning från klient %s, port %d\n",
                        inet_ntoa(clientName.sin_addr),
                        ntohs(clientName.sin_port));

                    FD_SET(clientSocket, &activeFdSet);

                    // Lägg till klienten i listan över klienter
                    for (int j = 0; j < MAXCLIENTS; j++) {
                        if (clients[j] == 0) {
                            clients[j] = clientSocket;
                            break;
                        }
                    }

                    // Skicka meddelande till andra klienter att en ny klient har anslutits
                    for (int j = 0; j < MAXCLIENTS; j++) {
                        if (clients[j] > 0 && clients[j] != clientSocket) {
                            sendMessageToClient(clients[j], "En ny klient har anslutits");
                        }
                    }
                }
                else {
                    // Data anländer på en redan ansluten socket
                    StruckToSent receivedData;
                    if (readMessageFromClient(i, &receivedData) < 0) {
                        close(i);
                        FD_CLR(i, &activeFdSet);
                        for (int j = 0; j < MAXCLIENTS; j++) {
                            if (clients[j] == i) {
                                clients[j] = 0;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    return 0;
}

