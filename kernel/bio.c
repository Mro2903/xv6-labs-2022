// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

#define NBUCKET 13

struct {
  struct spinlock locks[NBUCKET];
  struct buf buf[NBUF];
  struct buf hash_table[NBUCKET];
} bcache;

void
binit(void)
{
  struct buf *b;

  char name[16] = {0};

  for(int i = 0; i < NBUCKET; i++) {
    snprintf(name, sizeof(name), "bcache%d", i);
    initlock(&bcache.locks[i], name);
    // Create linked list of buffers for this hash bucket.
    bcache.hash_table[i].next = &bcache.hash_table[i];
    bcache.hash_table[i].prev = &bcache.hash_table[i];
  }
  // Insert all buffers into the hash bucket 0 list.
  for(b = bcache.buf; b < bcache.buf+NBUF; b++){
    b->next = bcache.hash_table[0].next;
    b->prev = &bcache.hash_table[0];
    initsleeplock(&b->lock, "buffer");
    bcache.hash_table[0].next->prev = b;
    bcache.hash_table[0].next = b;
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;

  acquire(&bcache.locks[blockno % NBUCKET]);

  // Is the block already cached?
  for(b = bcache.hash_table[blockno % NBUCKET].next; b != &bcache.hash_table[blockno % NBUCKET]; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      // if so lock and return it.
      b->refcnt++;
      release(&bcache.locks[blockno % NBUCKET]);
      acquiresleep(&b->lock);
      return b;
    }
  }

  release(&bcache.locks[blockno % NBUCKET]);

  // Not cached.
  for(int i = 0; i < NBUCKET; i++) {
    acquire(&bcache.locks[i]);
    // Try to find an unused buffer in a hash bucket.
      for(b = bcache.hash_table[i].prev; b != &bcache.hash_table[i]; b = b->prev){
        if(b->refcnt == 0) {
          // if so, move it to the hash bucket for the new block and return it.
          b->dev = dev;
          b->blockno = blockno;
          b->valid = 0;
          b->refcnt = 1;
          if(i != blockno % NBUCKET) {
            // Remove from old hash bucket.
            b->next->prev = b->prev;
            b->prev->next = b->next;
            release(&bcache.locks[i]);
            acquire(&bcache.locks[blockno % NBUCKET]);
            // Insert into new hash bucket.
            b->next = bcache.hash_table[blockno % NBUCKET].next;
            b->prev = &bcache.hash_table[blockno % NBUCKET];
            bcache.hash_table[blockno % NBUCKET].next->prev = b;
            bcache.hash_table[blockno % NBUCKET].next = b;
            release(&bcache.locks[blockno % NBUCKET]);
          }
          else {
            release(&bcache.locks[i]);
          }
          acquiresleep(&b->lock);
          return b;
        }
      }
    release(&bcache.locks[i]);
  }

  panic("bget: no buffers");
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  acquire(&bcache.locks[b->blockno % NBUCKET]);
  b->refcnt--;
  
  release(&bcache.locks[b->blockno % NBUCKET]);
}

void
bpin(struct buf *b) {
  acquire(&bcache.locks[b->blockno % NBUCKET]);
  b->refcnt++;
  release(&bcache.locks[b->blockno % NBUCKET]);
}

void
bunpin(struct buf *b) {
  acquire(&bcache.locks[b->blockno % NBUCKET]);
  b->refcnt--;
  release(&bcache.locks[b->blockno % NBUCKET]);
}


