
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <dlfcn.h>






typedef unsigned char int8;
typedef unsigned short int int16;
typedef unsigned int int32;


#define PROXY                   "127.0.0.1"
#define PROXYPORT                9050
#define USERNAME                 "toraliz"

/*		+----+----+----+----+----+----+----+----+----+----+....+----+
		| VN | CD | DSTPORT |      DSTIP        | USERID       |NULL|
		+----+----+----+----+----+----+----+----+----+----+....+----+
 # :	   1    1      2              4           variable       1
*/

struct proxy_request
{
    int8 vn;
    int8 cd;
    int16 dstport;
    int32 dstip;
    unsigned char userid[64];
};

struct proxy_response
{
      int8 vn;
      int8 cd;
      int16 _;
      int32 __;
};

typedef struct proxy_request Req;
#define reqsize      sizeof(struct proxy_request)
#define ressize      sizeof(struct proxy_response)
/*
     +----+----+----+----+----+----+----+----+
		| VN | CD | DSTPORT |      DSTIP        |
		+----+----+----+----+----+----+----+----+
:	   1    1      2              4
*/



typedef struct proxy_response res;
Req *request(struct sockaddr_in*);
// int main(int,char**);
 int connect(int , const struct sockaddr*,socklen_t );



// socket();
// connect();
// close();
// htons();
// inet_addr();