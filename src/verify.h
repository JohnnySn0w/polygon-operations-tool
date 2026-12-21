// Native host only. One background worker, joined before the result is read.
#pragma once
#include "wire.h"
#include <stdio.h>
#include <string.h>
extern void kit_begin(void *);
extern void kit_update(void *,const unsigned char *,size_t);
extern void kit_end(void *,unsigned char *);

static int check_entry(const char *path,const char *expected){
    FILE *file=fopen(path,"rb");
    if(!file) return KIT_MISSING;
    _Alignas(16) unsigned char context[256],buf[65536],digest[32];
    kit_begin(context);
    size_t n;
    while((n=fread(buf,1,sizeof(buf),file))) kit_update(context,buf,n);
    int error=ferror(file);
    fclose(file);
    if(error) return KIT_MISSING;
    kit_end(context,digest);
    const char *hex="0123456789abcdef";
    for(int i=0;i<32;i++){
        if(hex[digest[i]>>4]!=expected[2*i] || hex[digest[i]&15]!=expected[2*i+1]) return KIT_CHANGED;
    }
    return KIT_GOOD;
}
static bool safe_relative(const char *path){
    if(!*path || *path=='/' || strstr(path,"//") || strstr(path,"..")) return false;
    return strspn(path,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ._-+/()")==strlen(path);
}
static int verify_files(KitReport *out,bool verbose){
    *out=(KitReport){.state=KIT_INVALID};
    FILE *manifest=fopen("SHA256SUMS","rb");
    if(!manifest) return KIT_INVALID;
    char line[512],previous[440]="",tail;
    unsigned count;
    if(!fgets(line,sizeof(line),manifest) || sscanf(line,"# Polygon kit v1 %u%c",&count,&tail)!=2 ||
       tail!='\n' || !count || count>10000) goto end;
    while(fgets(line,sizeof(line),manifest)){
        size_t n=strlen(line);
        if(n<68 || line[n-1]!='\n' || line[64]!=' ' || line[65]!=' ' ||
           strspn(line,"0123456789abcdef")!=64) goto end;
        line[n-1]=0;
        const char *path=line+66;
        if(!safe_relative(path) || strcmp(path,previous)<=0 || strlen(path)>=sizeof(previous)) goto end;
        strcpy(previous,path);
        if(++out->checked>(int)count) goto end;
        int state=check_entry(path,line);
        if(state!=KIT_GOOD){
            if(!out->errors){
                out->state=state;
                size_t len=strlen(path);
                if(len>=sizeof(out->path)) snprintf(out->path,sizeof(out->path),"...%s",path+len-64);
                else strcpy(out->path,path);
            }
            out->errors++;
            if(verbose) fprintf(stderr,"%s  %s\n",state==KIT_MISSING?"Missing/unreadable":"Changed",path);
        }
    }
    if(ferror(manifest) || out->checked!=(int)count) goto end;
    if(!out->errors) out->state=KIT_GOOD;
    fclose(manifest);
    return out->state;
end:
    fclose(manifest);
    out->state=KIT_INVALID;
    return KIT_INVALID;
}
static int SDLCALL verify_worker(void *data){
    return verify_files(data,false);
}
static SDL_Thread *worker;
static KitReport kit_result;
