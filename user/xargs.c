#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/param.h"

int
read_line(char *buf, int max)
{
  int i, cc;
  char c;

  for(i=0; i+1 < max; ){
    cc = read(0, &c, 1);
    if(cc < 1)
      break;
    if(c == '\n' || c == '\r')
      break;
    buf[i++] = c;
  }
  buf[i] = '\0';
  return i;
}


int
main(int argc, char *argv[])
{
  char buf[100];
  char *newargv[MAXARG + 1];
  char *p;
  int nargs;

  if(argc < 2){
    fprintf(2, "Usage: xargs <command> [args...]\n");
    exit(1);
  }

  while(read_line(buf, sizeof(buf)) > 0){
    nargs = 0;
    newargv[nargs++] = argv[1];
    for(int i = 2; i < argc; i++){
      newargv[nargs++] = argv[i];
    }

    p = buf;
    while(*p != '\0'){
      while(*p == ' ' || *p == '\t')
        p++;
      if(*p == '\0')
        break;
      if(nargs == MAXARG){
        fprintf(2, "xargs: too many arguments\n");
        exit(1);
      }
      newargv[nargs++] = p;
      // split the line into arguments, null-terminating each one.
      while(*p != '\0' && *p != ' ' && *p != '\t')
        p++;
      if(*p == '\0')
        break;
      *p++ = '\0';
    }
    newargv[nargs] = 0;

    if(fork() == 0){
      exec(newargv[0], newargv);
      fprintf(2, "exec %s failed\n", newargv[0]);
      exit(1);
    }
    wait(0);
  }

  exit(0);
}