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
    int checksum;
    int windowSize;
    char data[1000];
} Packet;

void initSocketAdress(struct sockaddr_in *name, char *hostName, unsigned short int port);
int threeWayHandshake(int sock, struct sockaddr_in *serverName);
void sendPacket(int sock, Packet packet);

int main (int argc, char *argv[])
{
    int sock;
    struct sockaddr_in serverName;
    char hostName[hostNameLength];
    //Check arguments
    if (argv[1] == NULL)
    {
      perror("Usage: client [host name]/n");
      exit(EXIT_FAILURE);
    }
    else
    {
      strncpy(hostName, argv[1], hostNameLength);
      hostName[hostNameLength - 1] = '\0';
    }
    //Create socket
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0)
    {
      perror("Could not create a socket");
      exit(EXIT_FAILURE);
    }
    //Initialize the socket address
    initSocketAdress(&serverName, hostName, PORT);

    //Three way handshake
    if (threeWayHandshake(sock, &serverName) == 0)
    {
      printf("Three way handshake failed\n");
      close(sock);
      exit(EXIT_FAILURE);
    }
    else 
    {
      printf("Ready to send packets\n");
      fflush(stdout);
    }


   

    return 0;
}


void initSocketAdress(struct sockaddr_in *name, char *hostName, unsigned short int port) {
  struct hostent *hostInfo; 
  name->sin_family = AF_INET;     
  name->sin_port = htons(port);   
  hostInfo = gethostbyname(hostName); 
  if(hostInfo == NULL) {
    fprintf(stderr, "initSocketAddress - Unknown host %s\n",hostName);
    exit(EXIT_FAILURE);
  }
  name->sin_addr = *(struct in_addr *)hostInfo->h_addr;
}

int threeWayHandshake(int sock, struct sockaddr_in *serverName)
{
  Packet packet;
  socklen_t serverLen = sizeof(struct sockaddr_in);
 

  //Send SYN and windowsize
  packet.seqNum = 1;
  packet.ackNum = 0;
  packet.windowSize = 10;
  if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr *)serverName, serverLen) < 0)
  {
    perror("Failed to send SYN");
    return 0;
  }
  printf("SYN sent\n");
  fflush(stdout);


  //Receive SYN-ACK
  if (recvfrom(sock, &packet, sizeof(packet),0, NULL, NULL) < 0)
  {
    perror("Failed to receive SYN and ACK");
    fflush(stdout);
    return 0;
  }
  
  if (packet.ackNum == 1 && packet.seqNum == 2)
  {
    printf("SYN and ACK received\n");
    fflush(stdout);

    //Send ACK
    packet.seqNum = 3;
    packet.ackNum = 2;
    if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr *)serverName, serverLen) < 0)
    {
      perror("Failed to send ACK");
      return 0;
    }
    printf("ACK sent\n");
    fflush(stdout);
    return 1;

  }

  return 0;
}