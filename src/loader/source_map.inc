/* WSMP1 is compiler-produced data, never an executable metadata chunk. */
#include "common/sha256.inc"

static uint32_t map_u32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static bool map_utf8(const unsigned char *p,size_t size) {
    for(size_t i=0;i<size;){unsigned char c=p[i];if(c<128){i++;continue;}
        size_t n=c>=0xc2&&c<=0xdf?2:c>=0xe0&&c<=0xef?3:c>=0xf0&&c<=0xf4?4:0;
        if(!n||n>size-i)return false;
        for(size_t k=1;k<n;k++)if(p[i+k]<128||p[i+k]>191)return false;
        unsigned char next=p[i+1];
        if((c==0xe0&&next<0xa0)||(c==0xed&&next>=0xa0)||(c==0xf0&&next<0x90)||(c==0xf4&&next>=0x90))return false;
        i+=n;
    }return true;
}
static bool map_number(const unsigned char **cursor, const unsigned char *end,
                       size_t *value, unsigned char delimiter) {
    const unsigned char *p=*cursor;size_t n=0;
    if(p==end||*p<'0'||*p>'9')return false;
    while(p<end&&*p>='0'&&*p<='9'){
        unsigned digit=*p++-'0';if(n>(SIZE_MAX-digit)/10)return false;n=n*10+digit;
    }
    if(p==end||*p++!=delimiter)return false;
    *value=n;*cursor=p;return true;
}
static bool map_relative(const char *path) {
    if(!*path||*path=='/')return false;
    for(const unsigned char *p=(const unsigned char *)path;*p;p++)if(*p<32||*p==127||*p=='\\')return false;
    for(const char *p=path;*p;){const char *end=strchr(p,'/');size_t n=end?(size_t)(end-p):strlen(p);
        if(!n||(n==1&&*p=='.')||(n==2&&p[0]=='.'&&p[1]=='.'))return false;p+=n;if(*p)p++;
    }
    return true;
}
static Source *map_find(Capture *capture,const char *path) {
    size_t low=0,high=capture->count;
    while(low<high){size_t mid=low+(high-low)/2;int order=strcmp(path,capture->files[mid].relative);
        if(!order)return &capture->files[mid];if(order<0)high=mid;else low=mid+1;
    }return NULL;
}
static bool parse_source_map(Capture *capture,Source *metadata) {
    const unsigned char *p=(const unsigned char *)metadata->bytes,*end=p+metadata->length;
    if((size_t)(end-p)<71||memcmp(p,"WSMP1\n",6))goto invalid;
    p+=6;char expected[65];memcpy(expected,p,64);expected[64]=0;p+=64;
    if(p==end||*p++!='\n')goto invalid;
    size_t root_size,path_size,text_size,lines,bindings;
    if(!map_number(&p,end,&root_size,' ')||!map_number(&p,end,&path_size,' ')||
       !map_number(&p,end,&text_size,' ')||!map_number(&p,end,&lines,' ')||!map_number(&p,end,&bindings,'\n'))goto invalid;
    if(!root_size||root_size>=PATH_MAX||!path_size||path_size>=PATH_MAX||text_size>WS_MAX_FILE_BYTES||
       !lines||lines>1048576||bindings>65536||root_size+path_size>(size_t)(end-p)||text_size>(size_t)(end-p)-root_size-path_size)goto invalid;
    char root[PATH_MAX],relative[PATH_MAX],output[PATH_MAX];
    if(memchr(p,0,root_size)||memchr(p+root_size,0,path_size)||!map_utf8(p,root_size)||!map_utf8(p+root_size,path_size))goto invalid;
    memcpy(root,p,root_size);root[root_size]=0;p+=root_size;
    memcpy(relative,p,path_size);relative[path_size]=0;p+=path_size;
    if(root[0]!='/'||!map_relative(relative))goto invalid;
    size_t relative_size=strlen(relative);
    if(relative_size<4||strcmp(relative+relative_size-3,".ws"))goto invalid;
    size_t meta_size=strlen(metadata->relative);
    if(meta_size<7||meta_size-6>=sizeof output)goto invalid;
    memcpy(output,metadata->relative,meta_size-6);output[meta_size-6]=0;
    if(strlen(output)!=relative_size+1||memcmp(output,relative,relative_size-3)||strcmp(output+relative_size-3,".lua"))goto invalid;
    Source *source=map_find(capture,output);
    if(!source||source->declaration||source->metadata||source->map)goto invalid;
    char actual[65];sha256((const unsigned char *)source->bytes,source->length,actual);
    if(strcmp(actual,expected))goto invalid;
    WsSourceMap *map=calloc(1,sizeof *map);
    if(!map){errorf(capture->error,sizeof capture->error,"OUT_OF_MEMORY");return false;}
    source->map=map;
    map->path=copy_string(relative);char display[PATH_MAX];
    if(!join_path(display,root,relative))goto invalid;
    map->display_path=copy_string(display);
    if(!map->path||!map->display_path){errorf(capture->error,sizeof capture->error,"OUT_OF_MEMORY");return false;}
    map->text=(const char *)p;map->length=text_size;p+=text_size;
    if(lines>(size_t)(end-p)/4)goto invalid;
    size_t source_lines=1;for(size_t i=0;i<text_size;i++)if(map->text[i]=='\n')source_lines++;
    size_t generated_lines=1;for(size_t i=0;i<source->length;i++)if(source->bytes[i]=='\n')generated_lines++;
    if(lines!=generated_lines)goto invalid;
    map->lines=p;map->line_count=lines;
    for(size_t i=0;i<lines;i++)if(map_u32(p+4*i)>source_lines)goto invalid;
    p+=lines*4;
    if(bindings){map->bindings=calloc(bindings,sizeof *map->bindings);if(!map->bindings){errorf(capture->error,sizeof capture->error,"OUT_OF_MEMORY");return false;}}
    map->binding_count=bindings;
    for(size_t i=0;i<bindings;i++){
        if((size_t)(end-p)<13)goto invalid;
        SourceBinding *b=&map->bindings[i];b->length=map_u32(p);b->start=map_u32(p+4);b->end=map_u32(p+8);b->kind=p[12];p+=13;
        if(!b->length||b->length>512||b->length>(size_t)(end-p)||!b->start||b->end<b->start||b->end>lines||b->kind>1||memchr(p,0,b->length))goto invalid;
        b->name=p;p+=b->length;
    }
    if(p!=end)goto invalid;
    return true;
invalid:
    errorf(capture->error,sizeof capture->error,"INVALID_SOURCE_MAP: %s",metadata->relative);return false;
}

static bool source_maps(Capture *capture) {
    for(size_t i=0;i<capture->count;i++)if(capture->files[i].metadata&&!parse_source_map(capture,&capture->files[i]))return false;
    return true;
}
