// Native 115200 8N1 terminal. The UI can cycle names but cannot pass an arbitrary OS path.
#pragma once
#include "wire.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#ifdef _WIN32
#include <windows.h>
static HANDLE serial_handle=INVALID_HANDLE_VALUE;
static bool serial_active(void){return serial_handle!=INVALID_HANDLE_VALUE;}
#else
#include <dirent.h>
#include <unistd.h>
#include <termios.h>
#include <errno.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <poll.h>
#include <fcntl.h>
static int serial_fd=-1;
static struct termios original;
static bool serial_active(void){return serial_fd>=0;}
#endif
static char ports[128][40];
static int port_count,port_index;
static void serial_close(void){
    if(!serial_active()) return;
#ifdef _WIN32
    CloseHandle(serial_handle);
    serial_handle=INVALID_HANDLE_VALUE;
#else
    tcsetattr(serial_fd,TCSANOW,&original);
    close(serial_fd);
    serial_fd=-1;
#endif
}
static bool numbered_port(const char *name,const char *prefix){
    size_t n=strlen(prefix);
    return strncmp(name,prefix,n)==0 && name[n] && strlen(name+n)<=5 &&
        strspn(name+n,"0123456789")==strlen(name+n);
}
static int port_compare(const void *a,const void *b){
    return strcmp((const char *)a,(const char *)b);
}
static void serial_list(void){
    port_index=port_count=0;
#ifdef _WIN32
    char names[65536];
    if(!QueryDosDeviceA(NULL,names,sizeof(names))) return;
    for(char *p=names;*p && port_count<128;p+=strlen(p)+1)
        if(numbered_port(p,"COM")) strcpy(ports[port_count++],p);
#else
    DIR *d=opendir("/dev");
    if(!d) return;
    struct dirent *entry;
    while(port_count<128 && (entry=readdir(d))){
        const char *p=entry->d_name;
        if(numbered_port(p,"ttyACM") || numbered_port(p,"ttyUSB")){
            strcpy(ports[port_count],"/dev/");
            strcat(ports[port_count++],p);
        }
    }
    closedir(d);
#endif
    qsort(ports,port_count,sizeof(ports[0]),port_compare);
}
static bool serial_open(const char *name){
    if(serial_active()) return false;
#ifdef _WIN32
    char device[64];
    snprintf(device,sizeof(device),"\\\\.\\%s",name);
    HANDLE h=CreateFileA(device,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_EXISTING,0,NULL);
    if(h==INVALID_HANDLE_VALUE) return false;
    DCB config={.DCBlength=sizeof(DCB),.BaudRate=CBR_115200,.fBinary=TRUE,
        .ByteSize=8,.Parity=NOPARITY,.StopBits=ONESTOPBIT};
    COMMTIMEOUTS timeouts={.ReadIntervalTimeout=MAXDWORD,.WriteTotalTimeoutConstant=200};
    if(!SetCommState(h,&config) || !SetCommTimeouts(h,&timeouts)){
        CloseHandle(h);return false;
    }
    serial_handle=h;
#else
    int fd=open(name,O_RDWR|O_NOCTTY|O_CLOEXEC|O_NONBLOCK|O_NOFOLLOW);
    if(fd<0) return false;
    if(flock(fd,LOCK_EX|LOCK_NB) || tcgetattr(fd,&original)){close(fd);return false;}
    struct termios t=original;
    cfmakeraw(&t);
    t.c_cflag&=~(CSTOPB|CRTSCTS|PARENB|CSIZE);
    t.c_cflag|=CS8|CLOCAL|CREAD;
    t.c_cc[VMIN]=0;
    t.c_cc[VTIME]=0;
    if(cfsetispeed(&t,B115200) || cfsetospeed(&t,B115200) || tcsetattr(fd,TCSANOW,&t)){
        close(fd);return false;
    }
    serial_fd=fd;
#endif
    return true;
}
static bool serial_write(const char *data,int length){
    if(!serial_active() || length<1 || length>72) return false;
#ifdef _WIN32
    DWORD sent=0;
    return WriteFile(serial_handle,data,length,&sent,NULL) && sent==(DWORD)length;
#else
    return write(serial_fd,data,length)==length;
#endif
}
static int serial_read(char *data,int length){
    if(!serial_active()) return 0;
#ifdef _WIN32
    DWORD got=0;
    return ReadFile(serial_handle,data,length,&got,NULL)?(int)got:-1;
#else
    struct pollfd p={.fd=serial_fd,.events=POLLIN};
    int ready=poll(&p,1,0);
    if(ready<0 && errno==EINTR) return 0;
    if(ready<0 || (p.revents&(POLLERR|POLLHUP|POLLNVAL))) return -1;
    if(!ready) return 0;
    int n=read(serial_fd,data,length);
    return n<0 && (errno==EAGAIN || errno==EINTR)?0:n;
#endif
}
static PortMessage serial_command(const PortMessage *cmd){
    PortMessage r={0};
    if(cmd->kind==PORT_CLOSE){
        serial_close();port_count=0;r.kind=PORT_CLOSED;
    }else if(cmd->kind==PORT_WRITE){
        if(!serial_write(cmd->data,cmd->length)){
            serial_close();r.kind=PORT_LOST;
        }else r.kind=PORT_LIVE;
    }else if(!serial_active()){
        if(cmd->kind==PORT_LIST) serial_list();
        if(cmd->kind==PORT_NEXT && port_count) port_index=(port_index+1)%port_count;
        if(port_count){
            strcpy(r.data,ports[port_index]);
            r.length=port_count;
            r.kind=PORT_READY;
            if(cmd->kind==PORT_OPEN)
                r.kind=!strncmp(r.data,cmd->data,sizeof(cmd->data)) && serial_open(r.data)?PORT_LIVE:PORT_ERROR;
        }
    }
    return r;
}
