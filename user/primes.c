#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

void primes(int rp)
{
  int n;
  int prime = 0;

  if (read(rp, &prime, sizeof(prime)) != sizeof(prime)) {
    close(rp);
    return;
  }
  printf("prime %d\n", prime);

  int wp[2];
  if (pipe(wp) < 0) exit(1);

  while (read(rp, &n, sizeof(n)) == sizeof(n)) {
    if (n % prime != 0) {
      if (write(wp[1], &n, sizeof(n)) != sizeof(n)) exit(1);
    }
  }
  close(rp);
  if (fork() == 0) {
    close(wp[1]);
    primes(wp[0]);
  } else {
    close(wp[0]);
    close(wp[1]);
    wait(0);
  }
}

int
main(int argc, char *argv[])
{
  int p[2];
  if(pipe(p) < 0){
    fprintf(2, "pipe() failed\n");
    exit(1);
  }

  for(int i = 2; i < 35; i++){
    write(p[1], &i, sizeof(i));
  }
  
  if(fork() == 0){
    // child
    close(p[1]);
    primes(p[0]);
  } else {
    // parent
    close(p[0]);
    close(p[1]);
    wait(0);
  }

  exit(0);
}
