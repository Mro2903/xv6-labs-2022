#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "fs.h"
#include "sleeplock.h"
#include "fcntl.h"
#include "file.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  exit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return fork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return wait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int n;

  argint(0, &n);
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

uint64
sys_sleep(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64
sys_mmap(void)
{
  uint length;
  int prot, flags, fd;
  uint offset;
  argint(1, (int*)&length);
  argint(2, &prot);
  argint(3, &flags);
  argint(4, &fd);
  argint(5, (int*)&offset);

  struct proc *p = myproc();
  struct file *f = p->ofile[fd];

  if((prot & PROT_READ) && (f->readable == 0))
    return -1;
  if((prot & PROT_WRITE) && (f->writable == 0) && (flags & MAP_SHARED))
    return -1;

  uint64 addr = TRAPFRAME;
  for(int i = 0; i < VMA_MAX; i++) {
    if(p->vmas[i].file && p->vmas[i].start < addr) {
      addr = p->vmas[i].start;
    }
  }
  addr -= length;
  addr = PGROUNDDOWN(addr);

  for(int i = 0; i < VMA_MAX; i++) {
    if(p->vmas[i].file == 0) {
      p->vmas[i].file = f;
      p->vmas[i].start = addr;
      p->vmas[i].end = addr + length;
      p->vmas[i].prot = prot;
      p->vmas[i].flags = flags;
      p->vmas[i].offset = offset;
      filedup(f);
      return addr;
    }
  }

  return -1;
}

int munmap_vma(struct proc *p, struct vma *vma, uint64 addr, uint length) {
  if(vma->flags & MAP_SHARED) {
    // Write back mapped pages to the file
    for (uint64 a = addr; a < addr + length; a += PGSIZE) {
      if (walkaddr(p->pagetable, a) != 0) {
        int max = ((MAXOPBLOCKS-1-1-2) / 2) * BSIZE;
        int j = 0;
        while(j < PGSIZE){
          int n1 = PGSIZE - j;
          if(n1 > max) n1 = max;
          begin_op();
          ilock(vma->file->ip);
          int r = writei(vma->file->ip, 1, a + j, vma->offset + (a - vma->start) + j, n1);
          iunlock(vma->file->ip);
          end_op();
          if(r != n1) break;
          j += r;
        }
      }
    }
  }
  
  uvmunmap(p->pagetable, addr, length / PGSIZE, 1);
  
  if(addr == vma->start) {
    vma->start += length;
    vma->offset += length;
  } else {
    vma->end -= length;
  }
  
  if(vma->start >= vma->end) {
    fileclose(vma->file);
    vma->file = 0;
  }
  return 0;
}

uint64
sys_munmap(void)
{
  uint64 addr;
  uint length;
  argaddr(0, &addr);
  argint(1, (int*)&length);
  
  struct proc *p = myproc();
  for(int i = 0; i < VMA_MAX; i++) {
    struct vma *vma = &p->vmas[i];
    if(vma->file && addr >= vma->start && addr < vma->end) {
      if(addr + length > vma->end)
        return -1;
      
      return munmap_vma(p, vma, addr, length);
    }
  }
  return -1;
}
