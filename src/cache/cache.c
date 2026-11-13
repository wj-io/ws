#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#include "cache.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "common/sha256.inc"
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
static _Atomic size_t live_cache_resources;
/* Internal fault-injection ledger, not part of the public cache header/API. */
size_t ws_cache_live_for_testing(void){return atomic_load_explicit(&live_cache_resources,memory_order_relaxed);}
struct WsCache { char root[PATH_MAX]; };
struct WsCacheLease { WsCache cache; int fd; bool exclusive; char entry[PATH_MAX],output[PATH_MAX],generation[PATH_MAX]; };
static uint64_t now_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;}
static bool error_set(char *error,size_t n,const char *code){if(n)snprintf(error,n,"%s",code);return false;}
static bool join(char out[PATH_MAX],const char *a,const char *b){return snprintf(out,PATH_MAX,"%s/%s",a,b)<PATH_MAX;}
static bool hash_name(const char *s){if(strlen(s)!=64)return false;for(;*s;s++)if(!((*s>='0'&&*s<='9')||(*s>='a'&&*s<='f')))return false;return true;}
static bool private_dir(const char *path){struct stat st;return !lstat(path,&st)&&S_ISDIR(st.st_mode)&&st.st_uid==geteuid()&&!(st.st_mode&0022);}
static bool mkdirs(const char *path){
    char copy[PATH_MAX];if(strlen(path)>=sizeof copy)return false;snprintf(copy,sizeof copy,"%s",path);
    for(char *p=copy+1;;p++){if(*p!='/'&&*p)continue;char ch=*p;*p=0;
        struct stat st;if(lstat(copy,&st)){if(errno!=ENOENT||mkdir(copy,0700))return false;}
        else if(!S_ISDIR(st.st_mode)){if(!ch||!S_ISLNK(st.st_mode)||stat(copy,&st)||!S_ISDIR(st.st_mode))return false;}
        if(ch&&(stat(copy,&st)||((st.st_mode&0022)&&!(st.st_mode&S_ISVTX))))return false;
        *p=ch;if(!ch)break;
    }return private_dir(path);
}
static int lock_open(const WsCache *cache,const char *name){
    char path[PATH_MAX],relative[80];snprintf(relative,sizeof relative,"locks/%s.lock",name);
    if(!join(path,cache->root,relative))return -1;
    int fd=open(path,O_CREAT|O_RDWR|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW,0600);struct stat st;
    if(fd>=0&&(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&0077))){close(fd);return -1;}
    return fd;
}
static int regular_open(const char *path,int flags){
    int fd=open(path,flags|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW,0600);if(fd<0)return -1;
    struct stat st;if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&0022)){int saved=errno?errno:EINVAL;close(fd);errno=saved;return -1;}
    return fd;
}
static uint64_t entry_bytes(const char *entry);
static bool marker(const char *directory,const char *name,const char *value,bool create);
static bool quota_recount(const WsCache *cache,uint64_t *total){
    char root[PATH_MAX];if(!join(root,cache->root,"entries"))return false;DIR *dir=opendir(root);if(!dir)return false;
    *total=0;unsigned visited=0;bool ok=true;struct dirent *item;
    for(;;){errno=0;item=readdir(dir);if(!item){if(errno)ok=false;break;}
        if(!strcmp(item->d_name,".")||!strcmp(item->d_name,".."))continue;
        if(++visited>65536){ok=false;break;}
        if(!hash_name(item->d_name))continue;
        char path[PATH_MAX];if(join(path,root,item->d_name)&&private_dir(path)&&marker(path,".ws-cache-entry","WS-CACHE-ENTRY 1\n",false))
            *total+=entry_bytes(path);
    }
    closedir(dir);return ok;
}
static int quota_open(const WsCache *cache,bool wait,uint64_t *total,bool *recounted){
    *recounted=false;
    char path[PATH_MAX];if(!join(path,cache->root,"quota"))return -1;
    int fd=regular_open(path,O_CREAT|O_RDWR);if(fd<0)return -1;
    struct stat st;if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&0077)){close(fd);errno=EPERM;return -1;}
    if(flock(fd,LOCK_EX|(wait?0:LOCK_NB))){int saved=errno;close(fd);errno=saved;return -1;}
    char bytes[96];ssize_t n=pread(fd,bytes,sizeof bytes-1,0);*total=0;
    if(n<0){close(fd);return -1;}
    if(n>0)bytes[n]=0;
    if(!n||sscanf(bytes,"WS-CACHE-QUOTA 1\n%" SCNu64,total)!=1){
        if(!quota_recount(cache,total)){close(fd);errno=EIO;return -1;}*recounted=true;
    }
    return fd;
}
static bool quota_write(int fd,uint64_t total){
    char bytes[96];int n=snprintf(bytes,sizeof bytes,"WS-CACHE-QUOTA 1\n%" PRIu64 "\n",total);
    return pwrite(fd,bytes,(size_t)n,0)==n&&!ftruncate(fd,n);
}
static bool quota_adjust(const WsCache *cache,uint64_t bytes,bool add){
    uint64_t total;bool recounted;int fd=quota_open(cache,true,&total,&recounted);if(fd<0)return false;
    if(add)total=UINT64_MAX-total<bytes?UINT64_MAX:total+bytes;
    else if(!recounted)total=total>=bytes?total-bytes:0;
    bool ok=quota_write(fd,total);close(fd);return ok;
}
static uint64_t entry_bytes(const char *entry){
    char path[PATH_MAX],record[192],id[65],hash[65];uint64_t bytes=0;
    if(!join(path,entry,"complete"))return 0;int fd=regular_open(path,O_RDONLY);if(fd<0)return 0;
    ssize_t n=read(fd,record,sizeof record-1);close(fd);if(n<0)return 0;record[n]=0;
    if(sscanf(record,"WS-CACHE-COMPLETE 1\n%64s\n%64s\n%" SCNu64,id,hash,&bytes)!=3||!hash_name(id)||!hash_name(hash)||bytes>256u*1024u*1024u)return 0;
    return bytes;
}
static bool marker(const char *directory,const char *name,const char *value,bool create){
    char path[PATH_MAX];if(!join(path,directory,name))return false;
    int fd=regular_open(path,O_RDONLY);char bytes[128];
    if(fd<0&&errno==ENOENT&&create){fd=regular_open(path,O_WRONLY|O_CREAT|O_EXCL);
        if(fd<0)return marker(directory,name,value,false);
        size_t n=strlen(value);bool ok=write(fd,value,n)==(ssize_t)n;close(fd);return ok;}
    if(fd<0)return false;
    struct stat st;ssize_t n=read(fd,bytes,sizeof bytes);bool ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_uid==geteuid()&&!(st.st_mode&0077)&&n==(ssize_t)strlen(value)&&!memcmp(bytes,value,(size_t)n);
    close(fd);return ok;
}
WsCache *ws_cache_open(const char *directory,char *error,size_t capacity){
    if(capacity)snprintf(error,capacity,"CACHE_PATH_LIMIT");
    char selected[PATH_MAX];const char *path=directory;
    if(!path||!*path)path=getenv("WS_CACHE_DIR");
    if(!path||!*path){const char *home=getenv("HOME");
#ifdef __APPLE__
        if(!home||!*home){error_set(error,capacity,"CACHE_HOME_REQUIRED");return NULL;}
        if(snprintf(selected,sizeof selected,"%s/Library/Caches/ws",home)>=(int)sizeof selected)return NULL;
#else
        const char *xdg=getenv("XDG_CACHE_HOME");
        if((!xdg||!*xdg)&&(!home||!*home)){error_set(error,capacity,"CACHE_HOME_REQUIRED");return NULL;}
        if(snprintf(selected,sizeof selected,"%s%s/ws",xdg&&*xdg?xdg:home,xdg&&*xdg?"":"/.cache")>=(int)sizeof selected)return NULL;
#endif
        path=selected;
    }
    if(!mkdirs(path)){error_set(error,capacity,"CACHE_DIRECTORY: expected an owned non-writable-by-others directory without symlinks");return NULL;}
    struct stat root_mode;
    if(lstat(path,&root_mode)||(root_mode.st_mode&0077)){error_set(error,capacity,"CACHE_DIRECTORY_PRIVATE: use a private 0700 directory");return NULL;}
    WsCache *cache=calloc(1,sizeof *cache);if(!cache){error_set(error,capacity,"OUT_OF_MEMORY");return NULL;}
    char child[PATH_MAX];
    if(!realpath(path,cache->root)||!marker(cache->root,".ws-cache-root","WS-CACHE 1\n",true)||
       !join(child,cache->root,"entries")||!mkdirs(child)||!join(child,cache->root,"locks")||!mkdirs(child)){
        free(cache);error_set(error,capacity,"CACHE_DIRECTORY_INVALID");return NULL;}
    if(capacity)error[0]=0;
    atomic_fetch_add_explicit(&live_cache_resources,1,memory_order_relaxed);
    return cache;
}
void ws_cache_close(WsCache *cache){if(cache){atomic_fetch_sub_explicit(&live_cache_resources,1,memory_order_relaxed);free(cache);}}
const char *ws_cache_directory(const WsCache *cache){return cache?cache->root:NULL;}
const char *ws_cache_output(const WsCacheLease *lease){return lease?lease->output:NULL;}
const char *ws_cache_generation(const WsCacheLease *lease){return lease?lease->generation:NULL;}
void ws_cache_release(WsCacheLease *lease){if(lease){if(lease->fd>=0)close(lease->fd);atomic_fetch_sub_explicit(&live_cache_resources,1,memory_order_relaxed);free(lease);}}
static int compare_names(const void *a,const void *b){return strcmp((*(struct dirent *const *)a)->d_name,(*(struct dirent *const *)b)->d_name);}
static int scan_names(const char *path,struct dirent ***output,unsigned limit,uint64_t deadline,bool *more){
    *output=NULL;*more=false;DIR *dir=opendir(path);if(!dir)return -1;
    struct dirent **names=calloc(limit?limit:1,sizeof *names);if(!names){closedir(dir);return -1;}
    unsigned count=0;bool ok=true;struct dirent *item;
    for(;;){
        errno=0;item=readdir(dir);if(!item){if(errno)ok=false;break;}
        if(!strcmp(item->d_name,".")||!strcmp(item->d_name,".."))continue;
        if(count>=limit||(deadline&&now_ms()>=deadline)){*more=true;break;}
        names[count]=calloc(1,sizeof *item+strlen(item->d_name)+1);if(!names[count]){ok=false;break;}
        strcpy(names[count]->d_name,item->d_name);++count;
    }
    closedir(dir);
    if(!ok){for(unsigned i=0;i<count;i++)free(names[i]);free(names);return -1;}
    qsort(names,count,sizeof *names,compare_names);*output=names;return (int)count;
}
/* Sorted content proof, independent of readdir order. Bounded native buffers;
 * no links or nonregular files are accepted in an immutable code generation. */
static bool proof_walk(const char *path,Digest *digest,uint64_t *bytes,unsigned *files,unsigned depth){
    if(depth>64)return false;
    struct dirent **names=NULL;bool more=false;int count=scan_names(path,&names,8192-*files,0,&more);if(count<0)return false;bool ok=!more;*files+=(unsigned)count;
    for(int i=0;i<count;i++){
        const char *name=names[i]->d_name;
        if(!strcmp(name,".")||!strcmp(name,"..")){free(names[i]);continue;}
        char child[PATH_MAX];struct stat st;
        if(!ok||!join(child,path,name)||lstat(child,&st)){ok=false;free(names[i]);continue;}
        digest_update(digest,(const unsigned char *)name,strlen(name)+1);
        if(S_ISDIR(st.st_mode)){digest_update(digest,(const unsigned char *)"D",1);ok=proof_walk(child,digest,bytes,files,depth+1);digest_update(digest,(const unsigned char *)"E",1);}
        else if(S_ISREG(st.st_mode)&&st.st_size>=0&&st.st_size<=16*1024*1024){
            char length[32];int digits=snprintf(length,sizeof length,"F%" PRIu64 ":",(uint64_t)st.st_size);digest_update(digest,(const unsigned char *)length,(size_t)digits);
            *bytes+=(uint64_t)st.st_size;if(*bytes>256u*1024u*1024u){ok=false;free(names[i]);continue;}
            int fd=regular_open(child,O_RDONLY);struct stat before,after;
            if(fd<0){ok=false;free(names[i]);continue;}
            unsigned char buffer[8192];ssize_t n;uint64_t used=0;
            if(fstat(fd,&before)||!S_ISREG(before.st_mode)||before.st_ino!=st.st_ino||before.st_size!=st.st_size)ok=false;
            while(ok&&(n=read(fd,buffer,sizeof buffer))>0){digest_update(digest,buffer,(size_t)n);used+=(size_t)n;}
            if(!ok||n<0||fstat(fd,&after)||used!=(uint64_t)st.st_size||before.st_ino!=after.st_ino||before.st_size!=after.st_size||before.st_mtime!=after.st_mtime)ok=false;
            close(fd);
        }else ok=false;
        free(names[i]);
    }
    free(names);return ok;
}
static bool proof(const char *path,char out[65],uint64_t *bytes){
    Digest d={.h={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}};
    unsigned files=0;*bytes=0;if(!proof_walk(path,&d,bytes,&files,0))return false;
    uint64_t bits=d.count*8;unsigned char one=0x80,zero=0,tail[8];
    digest_update(&d,&one,1);while(d.used!=56)digest_update(&d,&zero,1);
    for(unsigned i=0;i<8;i++)tail[7-i]=(unsigned char)(bits>>(8*i));digest_update(&d,tail,8);
    char canonical[65];for(unsigned i=0;i<8;i++)snprintf(canonical+8*i,9,"%08" PRIx32,d.h[i]);canonical[64]=0;
    sha256((const unsigned char *)canonical,64,out);return true;
}
static bool complete(WsCacheLease *lease){
    char path[PATH_MAX],value[160],build[65],expected[65],actual[65];uint64_t bytes;
    if(!private_dir(lease->entry)||!marker(lease->entry,".ws-cache-entry","WS-CACHE-ENTRY 1\n",false)||!join(path,lease->entry,"complete"))return false;
    int fd=regular_open(path,O_RDONLY);if(fd<0)return false;
    ssize_t n=read(fd,value,sizeof value-1);close(fd);if(n<0)return false;value[n]=0;
    if(sscanf(value,"WS-CACHE-COMPLETE 1\n%64s\n%64s",build,expected)!=2||!hash_name(build)||!hash_name(expected))return false;
    char relative[128];snprintf(relative,sizeof relative,"compiled/.ws-generations/%s",build);
    char generations[PATH_MAX];
    return private_dir(lease->output)&&join(generations,lease->output,".ws-generations")&&private_dir(generations)&&
        join(lease->generation,lease->entry,relative)&&private_dir(lease->generation)&&proof(lease->generation,actual,&bytes)&&!strcmp(actual,expected);
}
static bool remove_tree_limited(int parent,const char *name,uint64_t *bytes,unsigned depth,uint64_t deadline,unsigned *nodes){
    if(depth>64||++*nodes>100000||(deadline&&now_ms()>=deadline)){errno=ETIMEDOUT;return false;}
    struct stat st;if(fstatat(parent,name,&st,AT_SYMLINK_NOFOLLOW))return false;
    if(!S_ISDIR(st.st_mode)){
        if(unlinkat(parent,name,0))return false;
        if(S_ISREG(st.st_mode)&&st.st_size>0)*bytes+=(uint64_t)st.st_size;
        return true;
    }
    int fd=openat(parent,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(fd<0)return false;
    DIR *dir=fdopendir(fd);if(!dir){close(fd);return false;}bool ok=true;struct dirent *item;
    while((item=readdir(dir))){
        if(!strcmp(item->d_name,".")||!strcmp(item->d_name,"..")||(!depth&&!strcmp(item->d_name,".ws-cache-entry")))continue;
        if(!remove_tree_limited(fd,item->d_name,bytes,depth+1,deadline,nodes)){ok=false;break;}
    }
    int saved=errno;
    if(ok&&!depth){struct stat marker_status;if(!fstatat(fd,".ws-cache-entry",&marker_status,AT_SYMLINK_NOFOLLOW)){
        if(unlinkat(fd,".ws-cache-entry",0))ok=false;else if(marker_status.st_size>0)*bytes+=(uint64_t)marker_status.st_size;
    }}
    closedir(dir);if(!ok){errno=saved;return false;}
    return !unlinkat(parent,name,AT_REMOVEDIR);
}
static bool remove_tree_fd(int parent,const char *name,uint64_t *bytes,unsigned depth){unsigned nodes=0;return remove_tree_limited(parent,name,bytes,depth,0,&nodes);}

WsCacheLease *ws_cache_acquire(WsCache *cache,const char *key,bool *hit,char *error,size_t capacity){
    if(!cache||!key||!hit){error_set(error,capacity,"CACHE_ARGUMENT");return NULL;}
    *hit=false;if(!hash_name(key)){error_set(error,capacity,"CACHE_KEY_INVALID");return NULL;}
    WsCacheLease *lease=calloc(1,sizeof *lease);if(!lease){error_set(error,capacity,"OUT_OF_MEMORY");return NULL;}lease->fd=-1;lease->cache=*cache;atomic_fetch_add_explicit(&live_cache_resources,1,memory_order_relaxed);
    char relative[80];snprintf(relative,sizeof relative,"entries/%s",key);
    if(!join(lease->entry,cache->root,relative)||!join(lease->output,lease->entry,"compiled"))goto failed;
    lease->fd=lock_open(cache,key);if(lease->fd<0)goto failed;
    uint64_t deadline=now_ms()+10000;struct timespec pause={0,10000000};
    while(flock(lease->fd,LOCK_SH|LOCK_NB)){if(errno!=EWOULDBLOCK||now_ms()>=deadline)goto failed;nanosleep(&pause,NULL);}
    if(complete(lease)){char path[PATH_MAX];if(join(path,lease->entry,"complete"))(void)utimensat(AT_FDCWD,path,NULL,AT_SYMLINK_NOFOLLOW);*hit=true;return lease;}
    (void)flock(lease->fd,LOCK_UN);
    while(flock(lease->fd,LOCK_EX|LOCK_NB)){if(errno!=EWOULDBLOCK||now_ms()>=deadline)goto failed;nanosleep(&pause,NULL);}
    lease->exclusive=true;
    if(complete(lease)){if(flock(lease->fd,LOCK_SH))goto failed;lease->exclusive=false;*hit=true;return lease;}
    struct stat st;
    if(!lstat(lease->entry,&st)){
        if(!private_dir(lease->entry)||!marker(lease->entry,".ws-cache-entry","WS-CACHE-ENTRY 1\n",false))goto failed;
        char entries[PATH_MAX];if(!join(entries,cache->root,"entries"))goto failed;
        int parent=open(entries,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);uint64_t removed=0;
        uint64_t old_bytes=entry_bytes(lease->entry);
        bool ok=parent>=0&&remove_tree_fd(parent,key,&removed,0);if(parent>=0)close(parent);if(!ok||!quota_adjust(cache,old_bytes,false))goto failed;
    }else if(errno!=ENOENT)goto failed;
    if(mkdir(lease->entry,0700)||!marker(lease->entry,".ws-cache-entry","WS-CACHE-ENTRY 1\n",true))goto failed;
    return lease;
failed:
    error_set(error,capacity,"CACHE_PREPARE_FAILED: unavailable, busy or invalid owned entry");ws_cache_release(lease);return NULL;
}
bool ws_cache_publish(WsCacheLease *lease,const char *build_id,char *error,size_t capacity){
    char relative[128],digest[65],value[192],path[PATH_MAX],temporary[PATH_MAX];uint64_t bytes;
    if(!lease||!build_id||!lease->exclusive||!hash_name(build_id))return error_set(error,capacity,"CACHE_PUBLISH_INVALID");
    snprintf(relative,sizeof relative,"compiled/.ws-generations/%s",build_id);
    if(!join(lease->generation,lease->entry,relative)||!proof(lease->generation,digest,&bytes))return error_set(error,capacity,"CACHE_INTEGRITY_FAILED");
    int n=snprintf(value,sizeof value,"WS-CACHE-COMPLETE 1\n%s\n%s\n%" PRIu64 "\n",build_id,digest,bytes);
    if(!join(path,lease->entry,"complete")||!join(temporary,lease->entry,".complete.tmp"))return error_set(error,capacity,"CACHE_PATH_LIMIT");
    int fd=regular_open(temporary,O_WRONLY|O_CREAT|O_TRUNC);
    if(fd<0)return error_set(error,capacity,"CACHE_PUBLISH_IO");
    bool ok=write(fd,value,(size_t)n)==n&&!fsync(fd);if(close(fd))ok=false;
    if(!ok)return error_set(error,capacity,"CACHE_PUBLISH_IO");
    uint64_t total;bool recounted;int quota=quota_open(&lease->cache,true,&total,&recounted);
    if(quota<0)return error_set(error,capacity,"CACHE_QUOTA_IO");
    ok=!rename(temporary,path)&&quota_write(quota,UINT64_MAX-total<bytes?UINT64_MAX:total+bytes);
    close(quota);
    if(!ok){(void)unlink(path);return error_set(error,capacity,"CACHE_PUBLISH_IO");}
    if(flock(lease->fd,LOCK_SH))return error_set(error,capacity,"CACHE_PUBLISH_IO");
    lease->exclusive=false;return true;
}
typedef struct PruneEntry {char name[65];uint64_t bytes;time_t used;bool incomplete;} PruneEntry;
static int oldest_first(const void *a,const void *b){const PruneEntry *x=a,*y=b;return x->used<y->used?-1:x->used>y->used?1:strcmp(x->name,y->name);}
bool ws_cache_prune(WsCache *cache,const WsCachePruneOptions *options,WsCachePruneResult *result,char *error,size_t capacity){
    if(!result)return error_set(error,capacity,"CACHE_PRUNE_OPTIONS");
    memset(result,0,sizeof *result);
    if(!cache||!options||options->max_scan<1||options->max_scan>65536||options->max_delete>65536||options->budget_ms<1||options->budget_ms>60000)
        return error_set(error,capacity,"CACHE_PRUNE_OPTIONS");
    int guard=lock_open(cache,"prune");if(guard<0)return error_set(error,capacity,"CACHE_PRUNE_LOCK");
    if(flock(guard,LOCK_EX|LOCK_NB)){int saved=errno;close(guard);if(saved!=EWOULDBLOCK)return error_set(error,capacity,"CACHE_PRUNE_LOCK");result->more=true;return true;}
    char root[PATH_MAX],cursor_path[PATH_MAX],cursor[65]="";
    if(!join(root,cache->root,"entries")||!join(cursor_path,cache->root,"prune.cursor")){close(guard);return error_set(error,capacity,"CACHE_PATH_LIMIT");}
    int cursor_fd=regular_open(cursor_path,O_RDONLY);
    if(cursor_fd>=0){ssize_t n=read(cursor_fd,cursor,64);close(cursor_fd);if(n!=64)cursor[0]=0;else cursor[64]=0;if(*cursor&&!hash_name(cursor))cursor[0]=0;}
    uint64_t deadline=now_ms()+options->budget_ms;bool enumeration_more=false;
    struct dirent **names=NULL;int count=scan_names(root,&names,65536,deadline,&enumeration_more);
    if(count<0){close(guard);return error_set(error,capacity,"CACHE_PRUNE_IO");}
    PruneEntry *entries=calloc(options->max_scan,sizeof *entries);size_t retained=0;result->more=enumeration_more;
    if(!entries){for(int i=0;i<count;i++)free(names[i]);free(names);close(guard);return error_set(error,capacity,"OUT_OF_MEMORY");}
    uint64_t quota_total=0;bool recounted;int quota=quota_open(cache,false,&quota_total,&recounted);
    if(quota<0){int saved=errno;for(int i=0;i<count;i++)free(names[i]);free(names);free(entries);close(guard);
        if(saved==EWOULDBLOCK){result->more=true;return true;}return error_set(error,capacity,"CACHE_QUOTA_IO");}
    result->total_bytes=quota_total;
    if(!count)result->total_bytes=0;
    bool reached_end=!enumeration_more;char last[65]="";
    for(int i=0;i<count;i++){
        const char *key=names[i]->d_name;
        if(!hash_name(key)||(*cursor&&strcmp(key,cursor)<=0))continue;
        if(result->scanned>=options->max_scan||now_ms()>=deadline){reached_end=false;result->more=true;break;}
        ++result->scanned;snprintf(last,sizeof last,"%s",key);
        char entry[PATH_MAX],complete_path[PATH_MAX];struct stat st;
        if(!join(entry,root,key)||!private_dir(entry)||!marker(entry,".ws-cache-entry","WS-CACHE-ENTRY 1\n",false))continue;
        PruneEntry *item=&entries[retained++];snprintf(item->name,sizeof item->name,"%s",key);
        if(!join(complete_path,entry,"complete")||lstat(complete_path,&st)||!S_ISREG(st.st_mode)){
            if(lstat(entry,&st)){++result->failed;continue;}item->incomplete=true;item->used=st.st_mtime;
        }else{
            item->used=st.st_mtime;char record[192];int fd=regular_open(complete_path,O_RDONLY);
            if(fd>=0){ssize_t n=read(fd,record,sizeof record-1);close(fd);if(n>0){record[n]=0;char id[65],hash[65];
                int fields=sscanf(record,"WS-CACHE-COMPLETE 1\n%64s\n%64s\n%" SCNu64,id,hash,&item->bytes);
                if(fields!=3||!hash_name(id)||!hash_name(hash)||item->bytes>256u*1024u*1024u){item->bytes=0;item->incomplete=true;}}}
        }

    }
    for(int i=0;i<count;i++)free(names[i]);free(names);
    qsort(entries,retained,sizeof *entries,oldest_first);
    int parent=open(root,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);time_t now=time(NULL);
    if(parent<0)++result->failed;
    for(size_t i=0;parent>=0&&i<retained;i++){
        PruneEntry *item=&entries[i];
        bool aged=options->max_age_seconds&&now>=item->used&&(uint64_t)(now-item->used)>=options->max_age_seconds;
        bool oversized=options->max_bytes&&result->total_bytes>options->max_bytes;
        if(!options->clear&&!item->incomplete&&!aged&&!oversized)continue;
        if(result->deleted>=options->max_delete||now_ms()>=deadline){result->more=true;break;}
        int fd=lock_open(cache,item->name);if(fd<0){++result->failed;continue;}
        if(flock(fd,LOCK_EX|LOCK_NB)){if(errno==EWOULDBLOCK)++result->skipped_in_use;else ++result->failed;close(fd);continue;}
        char entry[PATH_MAX];uint64_t freed=0;
        if(!join(entry,root,item->name)||!private_dir(entry)||!marker(entry,".ws-cache-entry","WS-CACHE-ENTRY 1\n",false)){
            close(fd);continue;
        }
        unsigned nodes=0;
        if(remove_tree_limited(parent,item->name,&freed,0,deadline,&nodes)){++result->deleted;result->freed_bytes+=freed;
            result->total_bytes=result->total_bytes>=item->bytes?result->total_bytes-item->bytes:0;
        }else{result->freed_bytes+=freed;if(errno==ETIMEDOUT)result->more=true;else ++result->failed;}
        close(fd);
    }
    if(parent>=0)close(parent);
    /* Persist a sorted scan cursor, so repeated bounded calls advance. */
    int fd=regular_open(cursor_path,O_WRONLY|O_CREAT|O_TRUNC);
    if(fd>=0){if(!reached_end&&*last&&(write(fd,last,64)!=64))++result->failed;close(fd);}else ++result->failed;
    if(!quota_write(quota,result->total_bytes))++result->failed;
    close(quota);free(entries);close(guard);
    if(result->failed)return error_set(error,capacity,"CACHE_PRUNE_PARTIAL_FAILURE");
    return true;
}
