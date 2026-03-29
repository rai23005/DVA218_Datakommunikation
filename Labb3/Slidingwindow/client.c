/* File: client.c
 * Trying out socket communication between processes using the Internet protocol family.
 * Usage: client [host name], that is, if a server is running on 'lab1-6.idt.mdh.se'
 * then type 'client lab1-6.idt.mdh.se' and follow the on-screen instructions.
 */
 /*************************************************************************************************************
  * Mikael Peimer  mpr22002                                                                                   *
  * Rasmus Anduri rai23005                                                                                    *
  * The client connects to a  server and you can send messages to it and also recive messages from the server.*
 **************************************************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

#define PORT 5555
#define hostNameLength 50
#define messageLength 256
#define MAXMSG 512

 // Strukt för att skicka till servern
typedef struct {
    int frequencyNumber;
    char Data[1000];
    unsigned short checksum;
} StruckToSent;

// Strukt från servern 
typedef struct {
    int ACK;
    int error_message;
} structFromServer;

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

//Checksumman beräkning
unsigned short calculateChecksum(const char* data, size_t dataSize) {
    unsigned short checksum = 0;
    for (size_t i = 0; i < dataSize; i++) {
        checksum += (unsigned char)data[i];  // Add each byte to checksum
    }
    return checksum;
}


void writeMessage(int fileDescriptor, const void* data, size_t dataSize) {
    StruckToSent* message = (StruckToSent*)data;
    message->checksum = calculateChecksum(message->Data, sizeof(message->Data));
    
    
    int nOfBytes;
    nOfBytes = write(fileDescriptor, data, dataSize);
    if (nOfBytes < 0) {
        perror("writeMessage - Could not write data\n");
        exit(EXIT_FAILURE);
    }
}


//Så svar från server och spara det i en strukt
structFromServer readAnswerFromServer(int fileDescriptor) {
    structFromServer receivedData;
    int nOfBytes;

    nOfBytes = read(fileDescriptor, &receivedData, sizeof(structFromServer));
    if (nOfBytes < 0) {
        perror("Could not read data from server\n");
        exit(EXIT_FAILURE);
    }
    else if (nOfBytes == 0) {
        fprintf(stderr, "No data received from server\n");
        exit(EXIT_FAILURE);
    }

    printf("Received struct from server:\n");
    return receivedData;
}




//Själva slidingwindow protokollet.

void slidingwindow(int sock, StruckToSent* array, int size) {
    int packet_to_send = 0;
    int windowsize = 5;
    int total_packets_to_send = size;
    int ack_to_expected = 0;
    int i = 0;
    int selectResult;
    structFromServer response;

    //Saker för timeout och användas med select()
    fd_set readfds; 
    struct timeval timeout; 

    //***********************************************************************************
    //Kontroll vart man är
    printf("Börjar slidingwindo \n");


    // Loopa för att skicka alla paket
    while (ack_to_expected < total_packets_to_send) {
        
        
        //Hantering av timeout 
        FD_ZERO(&readfds);
        FD_SET(sock, &readfds);

        // Sätt timeout till 2 sekunder
        timeout.tv_sec = 2;
        timeout.tv_usec = 0;

        // Skicka ut data i fönsterstorleken
        while (i < windowsize && packet_to_send < total_packets_to_send ) {
            
            printf("Sending Packet %d\n", packet_to_send);
            writeMessage(sock, &array[packet_to_send], sizeof(StruckToSent));
            

            packet_to_send++;
            i++;
        }

        // Vänta på att data ska bli tillgänglig för läsning på socket
       selectResult = select(sock + 1, &readfds, NULL, NULL, &timeout);
        if (selectResult < 0) {
            perror("select failed\n");
            exit(EXIT_FAILURE);
        }
        else if (selectResult == 0) {
            // Timeout: Inga data tillgängliga för läsning
            printf("Timeout: No ACK received, resending data starting from %d\n", ack_to_expected);
            packet_to_send = ack_to_expected;
            continue; // Gå tillbaka till början av while-loopen för att skicka om paketen
        }

        // Hantera svaret från servern 
        //Tar emot ackar /fel medelande från servern
        if (FD_ISSET(sock, &readfds)) {
            response = readAnswerFromServer(sock);


            switch (response.error_message) {
            case 1: // ACK mottagen
                printf("Received ACK: %d\n", response.ACK);
                if (response.ACK == ack_to_expected) {
                    ack_to_expected++;
                    i--;

                }
                else {
                    printf("Received wrong ACK, resending data starting from %d\n", ack_to_expected);
                    packet_to_send = ack_to_expected; // Skicka om data från det förväntade ACK-numret
                    i--;
                }
                break;

            case 0: // Fönstret på servern är fullt
                printf("Window Size at server is full\n");
                break;

            case -1: // Annat felmeddelande från servern
                printf("Wrong Checksum, resend %d\n", response.ACK);
                packet_to_send = ack_to_expected;
                break;

            default:
                // Hantera andra fall här
                break;
            }
        }
    }
}

int main(int argc, char* argv[]) {
    int sock;
    struct sockaddr_in serverName;
    char hostName[hostNameLength];

    if (argc != 2) {
        fprintf(stderr, "Usage: %s [host name]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    strncpy(hostName, argv[1], hostNameLength);
    hostName[hostNameLength - 1] = '\0';

    sock = socket(PF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("Could not create a socket\n");
        exit(EXIT_FAILURE);
    }

    initSocketAddress(&serverName, hostName, PORT);

    if (connect(sock, (struct sockaddr*)&serverName, sizeof(serverName)) < 0) {
        perror("Could not connect to server\n");
        exit(EXIT_FAILURE);
    }

    //**************************************************************************************
    //Test av sliding windo

    printf("Skapar Array att sända till servern\n");
    // Skapa och skicka array av StruckToSent-objekt
    int numObjects = 100;
    StruckToSent dataToSend[numObjects];

    // Fyll i arrayen med data
    for (int i = 0; i < numObjects; i++) {
        dataToSend[i].frequencyNumber = i;
        dataToSend[i].Data[0] = 'a' + i;
        dataToSend[i].Data[1] = '\0';
    }

    // Skicka arrayen med StruckToSent-objekt till servern
    slidingwindow(sock, dataToSend, numObjects);

    close(sock);
    return 0;
}
