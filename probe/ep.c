#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
static const char RESP[]="HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nSafe: no\r\nContent-Length: 13\r\n\r\nbrewing: none";
int main(){ int l=socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK,0),one=1; setsockopt(l,SOL_SOCKET,SO_REUSEPORT,&one,4); setsockopt(l,IPPROTO_TCP,TCP_NODELAY,&one,4);
 struct sockaddr_in a={AF_INET,htons(8080)}; bind(l,(void*)&a,16); listen(l,65535); int ep=epoll_create1(0); struct epoll_event e={EPOLLIN,{.fd=l}}; epoll_ctl(ep,1,l,&e);
 static char wb[16384],ob[65536]; struct epoll_event ev[512];
 for(;;){ int n=epoll_wait(ep,ev,512,-1); for(int i=0;i<n;i++){ int fd=ev[i].data.fd;
   if(fd==l){ for(int k=0;k<4;k++){ int c=accept4(l,0,0,SOCK_NONBLOCK); if(c<0)break; struct epoll_event e2={EPOLLIN,{.fd=c}}; epoll_ctl(ep,1,c,&e2);} continue; }
   int r=recv(fd,wb,16383,0); if(r<=0){ if(r==0||(ev[i].events&8)) close(fd); continue; }
   int ol=0; char *p=wb,*end=wb+r; while(p<end){ char *h=memmem(p,end-p,"\r\n\r\n",4); if(!h)break; char *cl=memmem(p,h-p,"Content-Length: ",16); int len=cl?atoi(cl+16):0; p=h+4+len; memcpy(ob+ol,RESP,sizeof RESP-1); ol+=sizeof RESP-1; }
   send(fd,ob,ol,MSG_NOSIGNAL); } } }
