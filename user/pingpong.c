#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"


int
main(int argc, char *argv[])
{
  int p[2];
  if(pipe(p) < 0){
    fprintf(2, "pipe() failed\n");
    exit(1);
  }

  char c;

  if(fork() == 0){
    // child
    if(read(p[0], &c, 1) != 1){
      fprintf(2, "read() failed\n");
      exit(1);
    }
    close(p[0]);
    printf("%d: received ping\n", getpid());
    write(p[1], "b", 1);
    close(p[1]);
  } else {
    // parent
    write(p[1], "a", 1);
    close(p[1]);
    if(read(p[0], &c, 1) != 1){
      fprintf(2, "read() failed\n");
      exit(1);
    }
    printf("%d: received pong\n", getpid());
    close(p[0]);
    wait(0);
  }
  
  exit(0);
}
