#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <linux/io_uring.h>
static const char RESP[]="HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nSafe: no\r\nContent-Length: 13\r\n\r\nbrewing: none";
#ifndef QD
#define QD 4096
#endif
#ifndef NB
#define NB 4096
#endif
#define BS 2048
static unsigned *sqt,*sqm,*sqa,*cqh,*cqt,*cqm; static struct io_uring_sqe *sqes; static struct io_uring_cqe *cqes; static unsigned ltail, pend;
static int RF; static struct io_uring_sqe *get(void){ if(pend>=QD){ __atomic_store_n(sqt,ltail,__ATOMIC_RELEASE); syscall(426,RF,pend,0,0,0,0); pend=0; } unsigned t=ltail++; struct io_uring_sqe *s=&sqes[t&*sqm]; memset(s,0,64); sqa[t&*sqm]=t&*sqm; pend++; return s; }
static char ob[8192][2048]; static char *bufs; static struct io_uring_buf_ring *br; static unsigned short btail;
static void addbuf(int bid){ struct io_uring_buf *b=&br->bufs[btail&(NB-1)]; b->addr=(unsigned long)(bufs+bid*BS); b->len=BS; b->bid=bid; btail++; }
static void prep_recv(int fd){ struct io_uring_sqe *s=get(); s->opcode=IORING_OP_RECV; s->fd=fd; s->ioprio=IORING_RECV_MULTISHOT; s->flags=IOSQE_BUFFER_SELECT; s->buf_group=0; s->user_data=(unsigned long)fd<<2|1; }
static void prep_send(int fd,int len){ struct io_uring_sqe *s=get(); s->opcode=IORING_OP_SEND; s->fd=fd; s->addr=(unsigned long)ob[fd]; s->len=len; s->msg_flags=MSG_NOSIGNAL; s->user_data=(unsigned long)fd<<2|2; }
static void prep_acc(int l){ struct io_uring_sqe *s=get(); s->opcode=IORING_OP_ACCEPT; s->fd=l; s->ioprio=IORING_ACCEPT_MULTISHOT; s->user_data=3; }
int main(){ int l=socket(AF_INET,SOCK_STREAM,0),one=1; setsockopt(l,SOL_SOCKET,SO_REUSEPORT,&one,4); setsockopt(l,IPPROTO_TCP,TCP_NODELAY,&one,4);
 struct sockaddr_in a={AF_INET,htons(8080)}; bind(l,(void*)&a,16); listen(l,65535);
 struct io_uring_params p; memset(&p,0,sizeof p); p.flags=(getenv("UF")?atoi(getenv("UF")):0)|IORING_SETUP_CQSIZE; p.cq_entries=CQ; int rf=syscall(425,QD,&p); if(rf<0){perror("setup");return 1;} RF=rf;
 size_t sz=p.sq_off.array+p.sq_entries*4, cs=p.cq_off.cqes+p.cq_entries*16; if(cs>sz)sz=cs;
 char *sq=mmap(0,sz,3,MAP_SHARED|MAP_POPULATE,rf,0); sqes=mmap(0,p.sq_entries*64,3,MAP_SHARED|MAP_POPULATE,rf,0x10000000);
 sqt=(void*)(sq+p.sq_off.tail); sqm=(void*)(sq+p.sq_off.ring_mask); sqa=(void*)(sq+p.sq_off.array);
 cqh=(void*)(sq+p.cq_off.head); cqt=(void*)(sq+p.cq_off.tail); cqm=(void*)(sq+p.cq_off.ring_mask); cqes=(void*)(sq+p.cq_off.cqes);
 bufs=malloc(NB*BS); br=mmap(0,NB*16,3,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
 struct io_uring_buf_reg reg={.ring_addr=(unsigned long)br,.ring_entries=NB,.bgid=0}; if(syscall(427,rf,IORING_REGISTER_PBUF_RING,&reg,1)){perror("pbuf");return 1;}
 for(int i=0;i<NB;i++)addbuf(i); __atomic_store_n(&br->tail,btail,__ATOMIC_RELEASE);
 ltail=*sqt; prep_acc(l);
 for(;;){ __atomic_store_n(sqt,ltail,__ATOMIC_RELEASE); syscall(426,rf,pend,1,1,0,0); pend=0;
   unsigned h=*cqh, t=__atomic_load_n(cqt,__ATOMIC_ACQUIRE);
   for(;h!=t;h++){ struct io_uring_cqe *c=&cqes[h&*cqm]; int res=c->res; unsigned long u=c->user_data; int fd=u>>2, op=u&3;
     if(op==3){ if(res>=0) prep_recv(res); if(!(c->flags&IORING_CQE_F_MORE)) prep_acc(l); }
     else if(op==1){ if(res<=0){ if(!(c->flags&IORING_CQE_F_MORE)) close(fd); continue; } int bid=c->flags>>16; char *q=bufs+bid*BS,*end=q+res; int ol=0;
       while(q<end){ char *hh=memmem(q,end-q,"\r\n\r\n",4); if(!hh)break; char *cl=memmem(q,hh-q,"Content-Length: ",16); int len=cl?atoi(cl+16):0; q=hh+4+len; memcpy(ob[fd]+ol,RESP,sizeof RESP-1); ol+=sizeof RESP-1; }
       addbuf(bid); send(fd,ob[fd],ol,MSG_NOSIGNAL); if(!(c->flags&IORING_CQE_F_MORE)) prep_recv(fd); }
   }
   __atomic_store_n(&br->tail,btail,__ATOMIC_RELEASE); __atomic_store_n(cqh,h,__ATOMIC_RELEASE); } }
