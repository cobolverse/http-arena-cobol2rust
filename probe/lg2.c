// gcannon-like: T threads, C connections each, 1 request in flight, N requests per connection then reconnect
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <errno.h>
static const char *R[] = {
 "POST /pot-3 HTTP/1.1\r\nHost: localhost:8080\r\nContent-Type: message/coffeepot\r\nAccept-Additions: Skim;q=0.5, Whisky, Vanilla;q=0.8\r\nContent-Length: 5\r\n\r\nstart",
 "POST /pot-0 HTTP/1.1\r\nHost: localhost:8080\r\nContent-Type: message/coffeepot\r\nContent-Length: 5\r\n\r\nstart",
 "POST /pot-7 HTTP/1.1\r\nHost: localhost:8080\r\nContent-Type: application/coffee-pot-command\r\nAccept-Additions: Rum;q=0.5, Cream;q=0.5\r\nContent-Length: 5\r\n\r\nstart",
 "POST /pot-1 HTTP/1.1\r\nHost: localhost:8080\r\nContent-Type: message/coffeepot\r\nAccept-Additions: Sugar;q=0.9, Cream\r\nContent-Length: 5\r\n\r\nstart",
 "POST koffie://localhost:8080/pot-4 HTTP/1.1\r\nHost: localhost:8080\r\nContent-Type: message/coffeepot\r\nContent-Length: 5\r\n\r\nstart",
 "POST /pot-2 HTTP/1.1\r\nHost: localhost:8080\r\nContent-Type: message/coffeepot\r\nAccept-Additions: Vanilla;q=0.4, Rum\r\nContent-Length: 5\r\n\r\nstart",
 "POST /pot-5 HTTP/1.1\r\nHost: localhost:8080\r\nContent-Type: message/coffeepot\r\nAccept-Additions: Cream\r\nContent-Length: 4\r\n\r\nstop",
 "POST /pot-9 HTTP/1.1\r\nHost: localhost:8080\r\nContent-Type: message/coffeepot\r\nAccept-Additions: Almond ; q=0.25 , Half-and-half,Chocolate;q=0.75\r\nContent-Length: 5\r\n\r\nstart"};
static int C=64,N=25,S=5; static volatile int stop=0; static long total[64], errs[64];
typedef struct { int fd, left, bl, k; char buf[4096]; } conn;
static int opn(int ep, conn *c){ int s=socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK,0); struct sockaddr_in sa={0}; sa.sin_family=AF_INET; sa.sin_port=htons(8080); sa.sin_addr.s_addr=htonl(0x7f000001);
 int one=1; setsockopt(s,IPPROTO_TCP,TCP_NODELAY,&one,4); connect(s,(void*)&sa,sizeof sa);
 c->fd=s; c->left=N; c->bl=0; struct epoll_event e={EPOLLOUT,{.ptr=c}}; epoll_ctl(ep,EPOLL_CTL_ADD,s,&e); return s; }
static void sendreq(int ep, conn *c){ const char *r=R[c->k++ % 8]; int l=strlen(r); if(write(c->fd,r,l)!=l){} c->bl=0;
 struct epoll_event e={EPOLLIN,{.ptr=c}}; epoll_ctl(ep,EPOLL_CTL_MOD,c->fd,&e); }
static void *run(void *a){ long id=(long)a; int ep=epoll_create1(0); conn *cs=calloc(C,sizeof(conn)); for(int i=0;i<C;i++){cs[i].k=i+id; opn(ep,&cs[i]);}
 struct epoll_event ev[256]; long n=0;
 while(!stop){ int k=epoll_wait(ep,ev,256,100); for(int i=0;i<k;i++){ conn *c=ev[i].data.ptr;
   if(ev[i].events&EPOLLOUT){ sendreq(ep,c); continue; }
   int r=read(c->fd,c->buf+c->bl,4096-c->bl); if(r<=0){ errs[id]++; close(c->fd); opn(ep,c); continue; } c->bl+=r;
   char *h=memmem(c->buf,c->bl,"\r\n\r\n",4); if(!h)continue; char *cl=memmem(c->buf,h-c->buf,"Content-Length: ",16);
   int len=cl?atoi(cl+16):0; if((h-c->buf)+4+len > c->bl) continue; n++;
   if(--c->left==0){ close(c->fd); opn(ep,c); } else { c->bl=0; const char *rq=R[c->k++ % 8]; int l=strlen(rq); if(write(c->fd,rq,l)!=l){} } } }
 total[id]=n; return 0; }
int main(int c,char**v){ int T=c>1?atoi(v[1]):2; if(c>2)C=atoi(v[2]); if(c>3)S=atoi(v[3]); pthread_t t[64];
 for(long i=0;i<T;i++)pthread_create(&t[i],0,run,(void*)i); sleep(S); stop=1; long sum=0,e=0;
 for(int i=0;i<T;i++){pthread_join(t[i],0); sum+=total[i]; e+=errs[i];} printf("%.0f responses/s (%ld errors)\n",(double)sum/S,e); return 0; }
