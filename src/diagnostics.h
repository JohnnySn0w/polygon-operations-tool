// Core process only. Log structured events, never arbitrary UI text or serial buffers.
#include <dirent.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <time.h>

#ifndef POLYGON_BUILD
#define POLYGON_BUILD "local"
#endif
#ifndef MODBUS_BUILD
#define MODBUS_BUILD "local"
#endif
enum { LOG_MAX=512*1024 };
static struct {
    char path[PATH_MAX],previous[PATH_MAX],modbus[PATH_MAX],result[160];
    long long start;
    unsigned long long received,sent;
    bool enabled,failed,local;
} support;

static long long ticks_ms(void){
    struct timespec t={0};
    clock_gettime(CLOCK_MONOTONIC,&t);
    return t.tv_sec*1000LL+t.tv_nsec/1000000;
}
static void timestamp(char stamp[32],const char *format){
    time_t now=time(NULL);
    struct tm utc;
    gmtime_r(&now,&utc);
    strftime(stamp,32,format,&utc);
}
static void trace_event(const char *format,...) __attribute__((format(printf,1,2)));
static void trace_event(const char *format,...){
    if(!support.enabled) return;
    int saved=errno;
    char stamp[32],body[320],line[448];
    timestamp(stamp,"%Y-%m-%dT%H:%M:%SZ");
    va_list args;
    va_start(args,format);
    vsnprintf(body,sizeof(body),format,args);
    va_end(args);
    int n=snprintf(line,sizeof(line),"%s +%lldms pid=%d %s\n",stamp,ticks_ms()-support.start,getpid(),body);
    struct stat st;
    if(!stat(support.path,&st) && st.st_size+n>LOG_MAX){
        if(rename(support.path,support.previous)){
            support.failed=true;
            errno=saved;
            return;
        }
    }
    int fd=open(support.path,O_APPEND|O_CREAT|O_WRONLY|O_CLOEXEC|O_NOFOLLOW,0600);
    support.failed=fd<0 || write(fd,line,n)!=n;
    if(fd>=0) close(fd);
    errno=saved;
}
static bool log_path(char *dest,const char *base,const char *name){
    return snprintf(dest,PATH_MAX,"%s/%s",base,name)<PATH_MAX;
}
static void diagnostics_init(const char *mode){
    support.start=ticks_ms();
    const char *base=getenv("LOCALAPPDATA");
    if(!base || !*base) base=getenv("XDG_DATA_HOME");
    char fallback[PATH_MAX],folder[PATH_MAX];
    if((!base || !*base) && !IsWindows() && getenv("HOME") &&
       log_path(fallback,getenv("HOME"),".local/share")) base=fallback;
    support.failed=true;
    if(!base || !*base || !log_path(folder,base,"Polygon/Operations Tool/Logs") ||
       !log_path(support.path,folder,"launcher.log") ||
       !log_path(support.previous,folder,"launcher.previous.log") ||
       !log_path(support.modbus,base,"Polygon/Device Configurator/Logs")) return;
    for(char *p=folder+1;*p;p++) if(*p=='/' && p[-1]!=':'){
        *p=0;
        mkdir(folder,0700);
        *p='/';
    }
    if(mkdir(folder,0700) && errno!=EEXIST) return;
    support.enabled=true;
    trace_event("session.start mode=%s build=%s platform=%s-x64 modbus=%s",mode,POLYGON_BUILD,
                IsWindows()?"windows":"linux",MODBUS_BUILD);
    struct utsname info;
    if(!uname(&info)) trace_event("os.release %s %s",info.sysname,info.release);
    trace_event("inventory blueeye=%s modbus=%s putty=%d firmware=%d manifest=%d",
        availability[tool_status(0)],availability[tool_status(1)],terminal_present(),
        !access("firmware/review.json",R_OK),!access("SHA256SUMS",R_OK));
}

// Bound the handoff even for a noisy configurator. Ignore symlinks and non-log files.
static bool append_tail(FILE *out,const char *path){
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if(fd<0) return false;
    struct stat st;
    bool ok=false;
    if(!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>0){
        off_t left=st.st_size;
        if(left>LOG_MAX){
            fputs("[earlier data omitted]\n",out);
            if(lseek(fd,left-LOG_MAX,SEEK_SET)<0){close(fd);return false;}
            left=LOG_MAX;
        }
        char buf[4096];
        while(left>0){
            ssize_t n=read(fd,buf,left>(off_t)sizeof(buf)?sizeof(buf):(size_t)left);
            if(n<=0 || fwrite(buf,1,n,out)!=(size_t)n) break;
            left-=n;
        }
        ok=left==0;
    }
    close(fd);
    return ok;
}
static bool append_modbus(FILE *out){
    DIR *dir=opendir(support.modbus);
    if(!dir) return false;
    char newest[PATH_MAX]="",path[PATH_MAX];
    struct timespec last={0};
    struct dirent *e;
    while((e=readdir(dir))){
        if(strncmp(e->d_name,"diagnostics-",12)) continue;
        const char *id=e->d_name+12;
        size_t n=strspn(id,"0123456789");
        if(!n || n>10 || strcmp(id+n,".log") || !log_path(path,support.modbus,e->d_name)) continue;
        struct stat st;
        if(lstat(path,&st) || !S_ISREG(st.st_mode) || !st.st_size) continue;
        if(st.st_mtim.tv_sec>last.tv_sec ||
           (st.st_mtim.tv_sec==last.tv_sec && st.st_mtim.tv_nsec>last.tv_nsec)){
            last=st.st_mtim;
            strcpy(newest,path);
        }
    }
    closedir(dir);
    return *newest && append_tail(out,newest);
}
static bool save_report(bool include_modbus){
    char stamp[32],name[96],path[PATH_MAX];
    timestamp(stamp,"%Y%m%d-%H%M%SZ");
    trace_event("report.request include_modbus=%d rx_bytes=%llu tx_requested=%llu",
                include_modbus,support.received,support.sent);
    int fd=-1;
    support.local=false;
    for(int local=0;local<=1 && fd<0;local++){
        if(local && !support.enabled) break;
        for(int i=0;i<100;i++){
            snprintf(name,sizeof(name),"Polygon-support-%s-%02d.txt",stamp,i);
            if(local){
                strcpy(path,support.path);
                char *leaf=strrchr(path,'/')+1;
                if(strlen(name)>=sizeof(path)-(size_t)(leaf-path)) break;
                strcpy(leaf,name);
            }else strcpy(path,name);
            fd=open(path,O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600);
            if(fd>=0){support.local=local;break;}
            if(errno!=EEXIST) break;
        }
    }
    FILE *out=fd<0?NULL:fdopen(fd,"wb");
    if(!out){
        if(fd>=0){close(fd);unlink(path);}
        strcpy(support.result,"Could not save report. Check folder permissions and free space.");
        return false;
    }
    fprintf(out,"Polygon Operations Tool | %s | %s x64 | %s\n"
        "Launcher timestamps UTC. Review before sharing.\n\n--- Launcher ---\n",
        POLYGON_BUILD,IsWindows()?"Windows":"Linux",stamp);
    if(support.failed) fputs("Warning: launcher logging unavailable or incomplete.\n",out);
    bool logs=append_tail(out,support.previous);
    logs|=append_tail(out,support.path);
    if(!logs) fputs("No launcher log available.\n",out);
    bool modbus=false;
    if(include_modbus){
        fputs("\n--- Latest Device Configurator session (local time) ---\n",out);
        modbus=append_modbus(out);
        if(!modbus) fputs("No readable Modbus log found.\n",out);
    }
    bool failed=ferror(out);
    if(fclose(out) || failed){
        unlink(path);
        strcpy(support.result,"Report write failed. Check free space.");
        return false;
    }
    snprintf(support.result,sizeof(support.result),"%s  /  %s%s",name,
        support.local?"Logs folder":"Kit folder",include_modbus&&!modbus?"  /  No Modbus log":"");
    trace_event("report.saved launcher=%d modbus=%d fallback=%d",logs,modbus,support.local);
    return true;
}
