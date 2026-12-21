#define SDL_MAIN_HANDLED
#include "cube.h"
#include <SDL3/SDL_main.h>
#include <stdlib.h>

#define CHECK(x) do{ if(!(x)){ fprintf(stderr,"Line %d failed: %s (%s)\n",__LINE__,#x,SDL_GetError()); return 1; } }while(0)
#define HEAD "STM32CubeProgrammer v2.22.0\r\n===== DFU Interface =====\r\n"
#define TOTAL "Total number of available STM32 device in DFU mode: "
#define ONE "Device Index   : USB1\r\nSerial number : 1234567890ABCDEF\r\n"
#define EXTRA "===== UART Interface =====\r\nSerial number : 9876543210\r\n"

static int parse(const char *text){
    char buf[1024];
    SDL_strlcpy(buf,text,sizeof(buf));
    DfuReport r={0};
    return cube_parse(buf,&r);
}
int main(int argc,char **argv){
    // This binary is built outside the kit. As a child it accepts only the list operation.
    if(argc!=1){
        if(argc!=3 || strcmp(argv[1],"-l") || strcmp(argv[2],"usb")) return 2;
        const char *mode=getenv("POLYGON_TEST_CLI");
        if(!mode) return 3;
        if(!strcmp(mode,"wait")) SDL_Delay(5000);
        if(!strcmp(mode,"overflow")) for(int i=0;i<1024;i++) puts(ONE);
        printf(HEAD TOTAL "1\r\n" ONE EXTRA);
        return !strcmp(mode,"fail");
    }
    SDL_SetMainReady();
    CHECK(SDL_Init(0));
    CHECK(parse(HEAD "No STM32 device in DFU mode connected\r\n")==DFU_NONE);
    CHECK(parse(HEAD TOTAL "0\n")==DFU_NONE);
    CHECK(parse(HEAD TOTAL "1\n" ONE EXTRA)==DFU_SINGLE);
    CHECK(parse(HEAD TOTAL "2\n" ONE "Device Index: USB2\nSerial number: 000001\n")==DFU_MULTIPLE);
    CHECK(parse(HEAD TOTAL "1\nDevice Index: USB1\n" EXTRA)==DFU_UNKNOWN);
    CHECK(parse(HEAD TOTAL "1\n" ONE ONE)==DFU_UNKNOWN);
    CHECK(parse(HEAD TOTAL "1\n" ONE "Error: failed\n")==DFU_ERROR);
    CHECK(parse(HEAD TOTAL "1\nDevice Index: USB1\nSerial number: nope!\n")==DFU_UNKNOWN);
    CHECK(parse("random text")==DFU_UNKNOWN);
    CubeScan s={0};
    SDL_Environment *env=SDL_GetEnvironment();
    CHECK(SDL_SetEnvironmentVariable(env,"POLYGON_CUBE_BIN","relative",true));
    cube_start(&s);
    CHECK(s.report.source==CUBE_BAD_PATH && !s.process);
    CHECK(SDL_SetEnvironmentVariable(env,"POLYGON_CUBE_BIN",SDL_GetBasePath(),true));
    const char *modes[]={"ok","fail","overflow","wait"};
    int expected[]={DFU_SINGLE,DFU_ERROR,DFU_ERROR,DFU_TIMEOUT};
    for(int i=0;i<4;i++){
        CHECK(SDL_SetEnvironmentVariable(env,"POLYGON_TEST_CLI",modes[i],true));
        cube_start(&s);
        CHECK(s.report.source==CUBE_CUSTOM && s.process);
        if(i==3) s.deadline=SDL_GetTicks()+80;
        while(!cube_poll(&s)) SDL_Delay(10);
        if(s.report.state!=expected[i]) fprintf(stderr,"%s returned state %d\n",modes[i],s.report.state);
        CHECK(s.report.state==expected[i] && !s.process);
        if(i==0){
            CHECK(!strcmp(s.report.serial,"1234567890ABCDEF") && !strcmp(s.report.version,"2.22.0"));
            s.deadline=0;
            CHECK(cube_poll(&s) && s.report.state==DFU_STALE);
        }
        CHECK(!s.report.serial[0] && !s.output[0]);
    }
    SDL_Quit();
    puts("Passed DFU list-only process, parser, invalid path, expiry, timeout, exit and size guards");
    return 0;
}
