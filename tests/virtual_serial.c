// Exercise the exact native transport without enumerating or opening a real device.
#define _GNU_SOURCE
#include "serial.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Failed line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(void){
    CHECK(numbered_port("COM19","COM") && !numbered_port("COM","COM") && !numbered_port("COM1/path","COM"));
    CHECK(numbered_port("ttyACM5","ttyACM") && !numbered_port("ttyUSB-1","ttyUSB"));
    CHECK(!serial_write("A",1));
    port_count=1;
    strcpy(ports[0],"synthetic");
    PortMessage cmd={.kind=PORT_OPEN,.data="different"};
    CHECK(serial_command(&cmd).kind==PORT_ERROR && !serial_active());
    char data[72]={0};
#ifdef _WIN32
    // Windows pipe models duplex byte transport only. COM configuration requires hardware.
    char name[96];
    snprintf(name,sizeof(name),"\\\\.\\pipe\\polygon-test-%lu",GetCurrentProcessId());
    HANDLE peer=CreateNamedPipeA(name,PIPE_ACCESS_DUPLEX|FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_BYTE|PIPE_READMODE_BYTE|PIPE_WAIT|PIPE_REJECT_REMOTE_CLIENTS,1,512,512,500,NULL);
    CHECK(peer!=INVALID_HANDLE_VALUE);
    serial_handle=CreateFileA(name,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_EXISTING,0,NULL);
    CHECK(serial_active());
    DWORD n=0;
    CHECK(WriteFile(peer,"OK\r\n",4,&n,NULL) && n==4);
#else
    int peer=posix_openpt(O_RDWR|O_NOCTTY|O_NONBLOCK);
    CHECK(peer>=0 && grantpt(peer)==0 && unlockpt(peer)==0);
    const char *name=ptsname(peer);
    CHECK(name && strlen(name)<sizeof(ports[0]));
    strcpy(ports[0],name);
    strcpy(cmd.data,name);
    CHECK(serial_command(&cmd).kind==PORT_LIVE && serial_active());
    struct termios t;
    CHECK(!tcgetattr(serial_fd,&t) && cfgetispeed(&t)==B115200 && cfgetospeed(&t)==B115200);
    CHECK((t.c_cflag&CSIZE)==CS8 && !(t.c_cflag&(CSTOPB|PARENB|CRTSCTS)) && !(t.c_lflag&(ECHO|ICANON)));
    CHECK(!serial_read(data,sizeof(data)));
    CHECK(write(peer,"OK\r\n",4)==4);
    struct pollfd inbound={.fd=serial_fd,.events=POLLIN};
    CHECK(poll(&inbound,1,500)==1);
#endif
    CHECK(serial_read(data,sizeof(data))==4 && !memcmp(data,"OK\r\n",4));
    CHECK(!serial_write(data,73));
    cmd=(PortMessage){.kind=PORT_WRITE,.length=7,.data="status\r"};
    CHECK(serial_command(&cmd).kind==PORT_LIVE);
#ifdef _WIN32
    CHECK(ReadFile(peer,data,sizeof(data),&n,NULL) && n==7);
    CloseHandle(peer);
#else
    struct pollfd outbound={.fd=peer,.events=POLLIN};
    CHECK(poll(&outbound,1,500)==1 && read(peer,data,sizeof(data))==7);
    close(peer);
#endif
    CHECK(!memcmp(data,"status\r",7));
    CHECK(serial_read(data,sizeof(data))<0);
    CHECK(serial_command(&(PortMessage){.kind=PORT_CLOSE}).kind==PORT_CLOSED);
    CHECK(!serial_active());
    puts("Virtual serial transport passed");
    return 0;
}
