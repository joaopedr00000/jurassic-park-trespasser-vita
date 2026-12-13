/* Lock/atomic subset for the segmented backend. No mmap or 4 GiB reservation. */
#include "host_os.h"
void hos_rdlock(hos_rwlock_t*l){pthread_rwlock_rdlock(l);}
void hos_wrlock(hos_rwlock_t*l){pthread_rwlock_wrlock(l);}
void hos_unlock_rd(hos_rwlock_t*l){pthread_rwlock_unlock(l);}
void hos_unlock_wr(hos_rwlock_t*l){pthread_rwlock_unlock(l);}
void hos_atomic_inc(volatile int32_t*v){__atomic_add_fetch(v,1,__ATOMIC_SEQ_CST);}
