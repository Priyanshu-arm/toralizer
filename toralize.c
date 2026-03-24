/* toralize.c*/
/*




*/
#include "toralize.h"


/* ip + port
  1.2.3.4 80

*/
Req *request(struct sockaddr_in *sock2){
  Req *req;
  req = malloc(reqsize);



  req->vn=4;
  req->cd=1;
  req->dstport= sock2->sin_port;
  req->dstip = sock2->sin_addr.s_addr;

  strncpy(req->userid,USERNAME, 7);
  
  return req;

}




  int connect(int s2, const struct sockaddr *sock2,
                   socklen_t addrlen){
 
  int s;
  struct  sockaddr_in sock;
  Req *req;
  res *res;
  char buf[ressize];
  int success;
  char temp[512];
         int (*p)(int , const struct sockaddr*,
                   socklen_t );///read about signature function
  

  /*predicate - proprty*/
  // if (argc < 3) {
  //   fprintf(stderr, "Usage: %s <host> <port>\n",
  //   argv[0]);

  //   return -1;
      
  // }

  // host = argv[1];
  // port = atoi(argv[2]);
  p = dlsym(RTLD_NEXT, "connect");

  s = socket(AF_INET,SOCK_STREAM,0);
  if (s < 0){
    perror("socket");

    return -1;
  }


  sock.sin_family = AF_INET;
  sock.sin_port = htons(PROXYPORT);
  sock.sin_addr.s_addr = inet_addr(PROXY);


  if(p(s, (struct sockaddr *)&sock, sizeof(sock))){
    perror("connect");
    return -1;
  }
 

  printf("Connected to proxy server\n");
  req = request((struct sockaddr_in *)sock2);
  write(s,req, reqsize);
  memset(buf,0, ressize);
  if(read(s, buf, ressize) < 1)
  {
    perror("read");
    free(req);
    close(s);

    return -1;
  }

res = (struct proxy_response *)buf;
  success = (res->cd == 90);
  if(!success){
    fprintf(stderr, " Unable to traverse the proxy"
      "the proxy, eror code: %d\n",
    res->cd);
close(s);
free(req);

return -1;

  }


  printf("successfully connected through the proxy ");
  
    dup2(s,s2);
    free(req);

    return 0;



  // close(s);
  // return 0;



}