// Native list-only adapter. No command line, file path or raw output crosses the wire.
#pragma once
#include "wire.h"
#include <SDL3/SDL.h>
#include <string.h>
#include <stdio.h>
#ifndef _WIN32
#include <unistd.h>
#endif

typedef struct {
    DfuReport report;
    SDL_Process *process;
    Uint64 deadline;
    size_t used;
    char output[32768];
    char directory[4096], exe[4096];
} CubeScan;

#ifdef _WIN32
#define CUBE_FILENAME "STM32_Programmer_CLI.exe"
#else
#define CUBE_FILENAME "STM32_Programmer_CLI"
#endif
static bool cube_location(CubeScan *s,const char *base,const char *suffix,int source){
    if(!base || !*base) return false;
#ifdef _WIN32
    if(!SDL_isalpha(base[0]) || base[1]!=':' || (base[2]!='/' && base[2]!='\\')) return false;
#else
    if(base[0]!='/') return false;
#endif
    if(SDL_snprintf(s->directory,sizeof(s->directory),"%s%s",base,suffix)>=(int)sizeof(s->directory) ||
       SDL_snprintf(s->exe,sizeof(s->exe),"%s/" CUBE_FILENAME,s->directory)>=(int)sizeof(s->exe)) return false;
    SDL_PathInfo info;
    if(!SDL_GetPathInfo(s->exe,&info) || info.type!=SDL_PATHTYPE_FILE) return false;
#ifndef _WIN32
    if(access(s->exe,X_OK)) return false;
#endif
    s->report.source=source;
    return true;
}
static void cube_find(CubeScan *s){
    s->report=(DfuReport){0};
    const char *custom=SDL_getenv("POLYGON_CUBE_BIN");
    if(custom && *custom){
        if(!cube_location(s,custom,"",CUBE_CUSTOM)) s->report.source=CUBE_BAD_PATH;
        return;
    }
    char *cwd=SDL_GetCurrentDirectory(); // Includes the final separator.
#ifdef _WIN32
    bool found=cube_location(s,cwd,"tools/windows/cube/bin",CUBE_PORTABLE);
#else
    bool found=cube_location(s,cwd,"tools/linux/cube/bin",CUBE_PORTABLE);
#endif
    SDL_free(cwd);
    if(found) return;
    const char *st="/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin";
#ifdef _WIN32
    cube_location(s,SDL_getenv("ProgramFiles"),st,CUBE_INSTALLED);
#else
    if(!cube_location(s,SDL_getenv("HOME"),st,CUBE_INSTALLED) &&
       !cube_location(s,"/opt",st,CUBE_INSTALLED))
        cube_location(s,"/opt","/STM32CubeProgrammer/bin",CUBE_INSTALLED);
#endif
}

static char *cube_trim(char *v){
    while(SDL_isspace((unsigned char)*v)) v++;
    size_t n=strlen(v);
    while(n && SDL_isspace((unsigned char)v[n-1])) v[--n]=0;
    return v;
}
static bool cube_token(char *dest,size_t size,const char *v,const char *allowed){
    size_t n=strlen(v);
    if(!n || n>=size || strspn(v,allowed)!=n) return false;
    memcpy(dest,v,n+1);
    return true;
}
// Only accept a complete DFU section. Ignore unrelated UART and ST-LINK serials.
static int cube_parse(char *buf,DfuReport *r){
    const char *numbers="0123456789";
    int count=-1,indices=0,serials=0;
    bool dfu=false;
    char *save=NULL;
    for(char *raw=SDL_strtok_r(buf,"\r\n",&save);raw;raw=SDL_strtok_r(NULL,"\r\n",&save)){
        char *line=cube_trim(raw);
        if(SDL_strcasestr(line,"error:") || SDL_strcasestr(line,"permission denied")) return DFU_ERROR;
        const char *version=strstr(line,"STM32CubeProgrammer v");
        if(version) cube_token(r->version,sizeof(r->version),version+strlen("STM32CubeProgrammer v"),"0123456789.");
        if(strstr(line,"===")){
            dfu=strstr(line,"DFU Interface")!=NULL;
            continue;
        }
        if(!dfu) continue;
        if(!strcmp(line,"No STM32 device in DFU mode connected")){
            if(count!=-1) return DFU_UNKNOWN;
            count=0;
            continue;
        }
        char *v=strchr(line,':');
        if(!v) continue;
        *v++=0;
        line=cube_trim(line); v=cube_trim(v);
        if(!strcmp(line,"Total number of available STM32 device in DFU mode") ||
           !strcmp(line,"Total number of available STM32 devices in DFU mode")){
            if(count!=-1 || !*v || strlen(v)>3 || strspn(v,numbers)!=strlen(v)) return DFU_UNKNOWN;
            count=SDL_atoi(v);
        }else if(!strcmp(line,"Device Index")){
            indices++;
            if(count<1 || strncmp(v,"USB",3) || !v[3] || strspn(v+3,numbers)!=strlen(v+3) ||
               !cube_token(r->index,sizeof(r->index),v,"USB0123456789")) return DFU_UNKNOWN;
        }else if(!SDL_strcasecmp(line,"Serial number")){
            serials++;
            if(!indices || !cube_token(r->serial,sizeof(r->serial),v,"0123456789abcdefABCDEF"))
                return DFU_UNKNOWN;
        }
    }
    if(count<0 || indices!=count || (count==1 && serials!=1)) return DFU_UNKNOWN;
    r->count=count;
    return count>1?DFU_MULTIPLE:count?DFU_SINGLE:DFU_NONE;
}
static void cube_finish(CubeScan *s,int state){
    if(s->process){
        if(state==DFU_TIMEOUT || state==DFU_STALE || state==DFU_ERROR) SDL_KillProcess(s->process,true);
        SDL_DestroyProcess(s->process);
        s->process=NULL;
    }
    if(state!=DFU_SINGLE){
        SDL_memset(s->report.index,0,sizeof(s->report.index));
        SDL_memset(s->report.serial,0,sizeof(s->report.serial));
    }
    SDL_memset(s->output,0,sizeof(s->output));
    s->used=0;
    s->report.state=state;
    s->deadline=SDL_GetTicks()+30000;
}
static void cube_start(CubeScan *s){
    if(s->process) return;
    cube_find(s);
    if(!s->report.source || s->report.source==CUBE_BAD_PATH) return;
    const char *argv[]={s->exe,"-l","usb",NULL};
    SDL_PropertiesID p=SDL_CreateProperties();
    if(p && SDL_SetPointerProperty(p,SDL_PROP_PROCESS_CREATE_ARGS_POINTER,argv) &&
#ifdef _WIN32
       // The packaged Linux SDL lacks spawn-chdir support. Use the absolute executable there.
       SDL_SetStringProperty(p,SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING,s->directory) &&
#endif
       SDL_SetNumberProperty(p,SDL_PROP_PROCESS_CREATE_STDIN_NUMBER,SDL_PROCESS_STDIO_NULL) &&
       SDL_SetNumberProperty(p,SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,SDL_PROCESS_STDIO_APP) &&
       SDL_SetBooleanProperty(p,SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN,true))
        s->process=SDL_CreateProcessWithProperties(p);
    SDL_DestroyProperties(p);
    s->report.state=s->process?DFU_BUSY:DFU_ERROR;
    s->deadline=SDL_GetTicks()+10000;
}
static bool cube_drain(CubeScan *s){
    SDL_IOStream *out=SDL_GetProcessOutput(s->process);
    if(!out) return false;
    while(s->used<sizeof(s->output)-1){
        size_t n=SDL_ReadIO(out,s->output+s->used,sizeof(s->output)-1-s->used);
        if(!n) return SDL_GetIOStatus(out)!=SDL_IO_STATUS_ERROR;
        s->used+=n;
    }
    return false;
}
static bool cube_poll(CubeScan *s){
    if(!s->process){
        if(s->report.state<DFU_NONE || s->report.state>DFU_MULTIPLE || SDL_GetTicks()<s->deadline) return false;
        cube_finish(s,DFU_STALE);
        return true;
    }
    int code=0;
    if(SDL_GetTicks()>=s->deadline) cube_finish(s,DFU_TIMEOUT);
    else if(!cube_drain(s)) cube_finish(s,DFU_ERROR);
    else if(!SDL_WaitProcess(s->process,false,&code)) return false;
    else if(code || !cube_drain(s) || memchr(s->output,0,s->used)) cube_finish(s,DFU_ERROR);
    else {
        s->output[s->used]=0;
        cube_finish(s,cube_parse(s->output,&s->report));
    }
    return true;
}
