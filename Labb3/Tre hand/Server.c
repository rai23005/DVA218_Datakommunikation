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

int makeSocket(unsigned short int port);
int threeWayHandshake(int sock, struct sockaddr_in *clientName);

int main(int argc, char *argv[])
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
  if (threeWayHandshake(sock, &clientName)==0)
  {
    printf("three way handshake failed");
    fflush(stdout);
    close(sock);
  }
   else
   {
    printf("ACK received, Ready to recieve packets\n");
    fflush(stdout);
   }   
    return 0;
}


int makeSocket(unsigned short int port)
{
    int sock;
    struct sockaddr_in name;
   

    sock = socket(AF_INET,SOCK_DGRAM,0);
    if(sock < 0) {
    perror("Could not create a socket\n");
    exit(EXIT_FAILURE);
  }

   name.sin_family = AF_INET;
   name.sin_port = htons(port);
   name.sin_addr.s_addr = htonl(INADDR_ANY);
   if(bind(sock, (struct sockaddr *)&name, sizeof(name)) < 0) {
    perror("Could not bind a name to the socket\n");
    close(sock);
    exit(EXIT_FAILURE);
  }
  return (sock);
}
int threeWayHandshake(int sock, struct sockaddr_in *clientName)
{
  Packet packet;
  socklen_t clientLen = sizeof(struct sockaddr_in);
  //Receive SYN
 if (recvfrom(sock, &packet, sizeof(packet), 0, (struct sockaddr *)clientName, &clientLen) < 0)
 {
  perror("recv faileed");
  fflush(stdout);
  return 0;
 }

 if(packet.seqNum == 1 && packet.ackNum == 0)
 {
  printf("Recieved SYN and window size: %d\nSending SYN and ACK\n", packet.windowSize);
  fflush(stdout);
  packet.ackNum = 1;
  packet.seqNum = 2;
  if (sendto(sock, &packet, sizeof(Packet), 0, (struct sockaddr *)clientName, clientLen) < 0)
  {
    perror("send failed");
    return 0;
  }
  printf("SYN and ACK sent\n");
  fflush(stdout);
 }
 
 //Receive Ack
 if (recvfrom(sock, &packet, sizeof(packet), 0, (struct sockaddr *)clientName, &clientLen) < 0)
 {
  perror("recv faileed");
  return 0;
 }
 if (packet.seqNum == 3 && packet.ackNum == 2)
 {
  return 1;
 }
 return 0;
}
