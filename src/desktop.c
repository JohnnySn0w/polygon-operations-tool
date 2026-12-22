// Native desktop bridge. Serial paths come only from local port enumeration.
#ifndef _WIN32
#define _DEFAULT_SOURCE
#endif
#include "wire.h"
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <setupapi.h>
#include <io.h>
#include <fcntl.h>
#include <direct.h>
static int inventory(void) {
    HDEVINFO list = SetupDiGetClassDevsA(NULL, "USB", NULL, DIGCF_PRESENT|DIGCF_ALLCLASSES);
    if (list == INVALID_HANDLE_VALUE) return FAILED;
    SP_DEVINFO_DATA entry = {.cbSize=sizeof(entry)};
    int mask=0;
    for(DWORD i=0; SetupDiEnumDeviceInfo(list,i,&entry); ++i){
        char id[512];
        unsigned vid,pid;
        if(SetupDiGetDeviceInstanceIdA(list,&entry,id,sizeof(id),NULL) &&
           sscanf(id,"USB\\VID_%4x&PID_%4x",&vid,&pid)==2) mask |= classify(vid,pid);
    }
    if(GetLastError()!=ERROR_NO_MORE_ITEMS) mask |= FAILED;
    SetupDiDestroyDeviceInfoList(list);
    return mask;
}
#else
#include <dirent.h>
#include <unistd.h>
static unsigned attr(const char *device,const char *key) {
    char path[512];
    snprintf(path,sizeof(path),"/sys/bus/usb/devices/%s/%s",device,key);
    FILE *fp=fopen(path,"r");
    unsigned n=0;
    if(fp){ if(fscanf(fp,"%x",&n)!=1) n=0; fclose(fp); }
    return n;
}
static int inventory(void) {
    DIR *d=opendir("/sys/bus/usb/devices");
    if(!d) return FAILED;
    struct dirent *e;
    int mask=0;
    while((e=readdir(d))){
        if(e->d_name[0]=='.'||strchr(e->d_name,':')) continue;
        mask |= classify(attr(e->d_name,"idVendor"),attr(e->d_name,"idProduct"));
    }
    closedir(d);
    return mask;
}
#endif

#include "cube.h"
#include "verify.h"
#include "serial.h"
static PortMessage port_message;
static bool port_changed,typing;
static CubeScan cube;
static bool cube_changed;
static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static SDL_Tray *tray;
static SDL_Cursor *hand;
static Frame pixels;
static View view;
static bool running=true, restore=false,smoke=false;
static int devices;

static void SDLCALL menu_action(void *quit, SDL_TrayEntry *item) {
    (void)item;
    if(quit) running=false;
    else restore=true;
}
static void make_tray(SDL_Surface *icon) {
    if(!(tray=SDL_CreateTray(icon,"Polygon Operations Tool"))) return;
    SDL_TrayMenu *menu=SDL_CreateTrayMenu(tray);
    if(menu){
        SDL_TrayEntry *show=SDL_InsertTrayEntryAt(menu,-1,"Open Polygon",SDL_TRAYENTRY_BUTTON);
        SDL_TrayEntry *exit_item=SDL_InsertTrayEntryAt(menu,-1,"Quit",SDL_TRAYENTRY_BUTTON);
        if(show && exit_item){
            SDL_SetTrayEntryCallback(show,menu_action,NULL);
            SDL_SetTrayEntryCallback(exit_item,menu_action,menu);
            return;
        }
    }
    SDL_DestroyTray(tray);
    tray=NULL;
}
static void show(void){
    SDL_ShowWindow(window);
    if(SDL_GetWindowFlags(window)&SDL_WINDOW_MINIMIZED) SDL_RestoreWindow(window);
    SDL_RaiseWindow(window);
}
static bool present(void){
    if(!SDL_RenderClear(renderer) || !SDL_RenderTexture(renderer,texture,NULL,NULL)) return false;
    if(smoke){
        // Sample the actual SDL output before presenting. A check on the
        // source image alone would miss letterboxing added by the renderer.
        int w,h;
        if(!SDL_GetRenderOutputSize(renderer,&w,&h)) return false;
        SDL_Rect edges[]={{0,h/2,1,1},{w-1,h/2,1,1},{w/2,0,1,1},{w/2,h-1,1,1}};
        for(int i=0;i<4;i++){
            Uint8 r,g,b,a;
            SDL_Surface *sample=SDL_RenderReadPixels(renderer,&edges[i]);
            if(!sample) return false;
            bool ok=SDL_ReadSurfacePixel(sample,0,0,&r,&g,&b,&a) && r>220 && g>220 && b>220;
            SDL_DestroySurface(sample);
            if(!ok) return SDL_SetError("Unfilled edge %d at %dx%d",i,w,h);
        }
    }
    return SDL_RenderPresent(renderer);
}
static bool watch_child;
static int port_error;
static int native_error(void){
#ifdef _WIN32
    return (int)GetLastError();
#else
    return errno;
#endif
}
static bool send_event(int event,int x,int y){
    Request q={event,x,y,devices,tray!=NULL,view,{.cube=cube.report}};
    if(event==KIT_EVENT) q.kit=kit_result;
    if(event==TEXT_EVENT || event==PORT_EVENT) q.port=port_message;
    Reply r;
    if(fwrite(&q,sizeof(q),1,stdout)!=1 || fflush(stdout)) return false;
    if(event==STOP) return true;
    if(fread(&r,sizeof(r),1,stdin)!=1) return false;
    watch_child=!!(r.flags&WATCH_CHILD);
    if(r.flags & PAINT){
        if(fread(pixels,frame_bytes(view.pixels),1,stdin)!=1 ||
           !SDL_UpdateTexture(texture,NULL,pixels,view.pixels.w*4) || !present()) return false;
        if(typing!=!!(r.flags&TEXT_MODE)){
            typing=!!(r.flags&TEXT_MODE);
            if(typing) SDL_StartTextInput(window);
            else SDL_StopTextInput(window);
        }
    }
    if(r.flags&PORT_COMMAND){
        PortMessage cmd;
        if(fread(&cmd,sizeof(cmd),1,stdin)!=1 || smoke) return false;
        port_message=serial_command(&cmd);
        port_error=port_message.kind==PORT_ERROR || port_message.kind==PORT_LOST?native_error():0;
        port_changed=true;
    }
    SDL_SetCursor((r.flags & HAND) && hand ? hand : SDL_GetDefaultCursor());
    if((r.flags & HIDE) && tray) SDL_HideWindow(window);
    if(r.flags & ALERT){
        show();
        SDL_FlashWindow(window,SDL_FLASH_BRIEFLY);
    }
    if(!smoke && (r.flags & (SCAN_USB|FIND_CUBE))){
        if(r.flags & SCAN_USB) cube_start(&cube);
        else if(!cube.process) cube_find(&cube);
        cube_changed=true;
    }
    if((r.flags & CHECK_KIT) && !worker){
        worker=SDL_CreateThread(verify_worker,"verify-kit",&kit_result);
        if(!worker){
            kit_result=(KitReport){.state=KIT_UNAVAILABLE};
            return send_event(KIT_EVENT,0,0);
        }
    }
    return true;
}

static bool resize_view(void){
    int w,h;
    if(!SDL_GetRenderOutputSize(renderer,&w,&h)) return false;
    if(w<=0 || h<=0) return true;
    View next=viewport(w,h,SDL_GetWindowDisplayScale(window));
    if(!memcmp(&view,&next,sizeof(view))) return true;
    bool initial=!texture;
    if(view.pixels.w!=next.pixels.w || view.pixels.h!=next.pixels.h){
        SDL_Texture *new_texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,
            SDL_TEXTUREACCESS_STREAMING,next.pixels.w,next.pixels.h);
        if(!new_texture) return false;
        if(texture) SDL_DestroyTexture(texture);
        texture=new_texture;
    }
    view=next;
    return send_event(initial?START:RESIZE,0,0);
}
static bool pointer_event(int type,float x,float y){
    int w,h;
    if(!SDL_GetWindowSize(window,&w,&h) || w<=0 || h<=0) return true;
    return send_event(type,(int)(x*view.layout.w/w),(int)(y*view.layout.h/h));
}
static SDL_Window *create_window(void){
    float x=0,y=0;
    SDL_GetGlobalMouseState(&x,&y);
    SDL_Point cursor={(int)x,(int)y};
    SDL_DisplayID display=SDL_GetDisplayForPoint(&cursor);
    if(!display) display=SDL_GetPrimaryDisplay();
    SDL_Rect area;
    if(!SDL_GetDisplayUsableBounds(display,&area) && !SDL_GetDisplayBounds(display,&area))
        area=(SDL_Rect){0,0,1280,800};
    Size start=initial_size(area.w,area.h);
    SDL_Window *win=SDL_CreateWindow("Polygon Operations Tool",start.w,start.h,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if(win){
        SDL_SetWindowMinimumSize(win,SDL_min(start.w,640),SDL_min(start.h,420));
        SDL_SetWindowPosition(win,area.x+(area.w-start.w)/2,area.y+(area.h-start.h)/2);
    }
    return win;
}

int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"--verify")){
        int state=verify_files(&kit_result,true);
        if(state==KIT_INVALID) fprintf(stderr,"Missing or invalid SHA256SUMS\n");
        printf("%d files checked, %d mismatches\n",kit_result.checked,kit_result.errors);
        return state==KIT_GOOD?0:1;
    }
    if(argc==2 && !strcmp(argv[1],"--probe")){
        char cwd[4096];
#ifdef _WIN32
        if(!_getcwd(cwd,sizeof(cwd))) return 2;
        return !strstr(cwd,"\\runtime\\windows");
#else
        if(!getcwd(cwd,sizeof(cwd))) return 2;
        return !strstr(cwd,"/runtime/linux");
#endif
    }
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    smoke=argc==2 && strcmp(argv[1],"--smoke")==0;
    SDL_SetMainReady();
    SDL_SetAppMetadata("Polygon Operations Tool","0.1","com.polygon.operations");
    int stage=1;
    if(!SDL_Init(SDL_INIT_VIDEO)) goto error;
    stage=2;
    window=create_window();
    if(!window) goto error;
    stage=3;
    renderer=SDL_CreateRenderer(window,"software");
    if(!renderer) goto error;
    hand=SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    SDL_Surface *icon=SDL_LoadPNG("assets/polygon.png");
    if(icon) SDL_SetWindowIcon(window,icon);
    make_tray(icon);
    if(icon) SDL_DestroySurface(icon);
    devices=inventory();
    if(!smoke) SDL_ShowWindow(window);
    stage=4;
    if(!resize_view()) goto error;
    stage=5;
    if(smoke) {
        fprintf(stderr,"SDL %s, USB mask %d, tray %s\n",SDL_GetCurrentVideoDriver(),devices,tray?"available":"unavailable");
        fprintf(stderr,"Launch %dx%d pixels, layout %dx%d\n",view.pixels.w,view.pixels.h,view.layout.w,view.layout.h);
        if(!SDL_SetWindowSize(window,1366,768) || !SDL_SyncWindow(window) || !resize_view()) goto error;
        int w,h;
        if(!SDL_GetWindowSize(window,&w,&h)) goto error;
        float x=(view.layout.w-100.f)*w/view.layout.w;
        // Tools, Devices, Terminal and Kit have a stable tab order even without a tray.
        if(!send_event(TAB,1,0) || !send_event(TAB,1,0) || !send_event(ENTER,0,0) ||
           !pointer_event(CLICK,x,109.f*h/view.layout.h) || !pointer_event(CLICK,x,240.f*h/view.layout.h) ||
           !send_event(BACK,0,0) || !send_event(TAB,-1,0) || !send_event(ENTER,0,0) ||
           !send_event(HOME,0,0)) goto error;
        // Drive the virtual terminal and practice barcode through the same pipe as SDL input.
        if(!send_event(TAB,1,0) || !send_event(TAB,1,0) || !send_event(TAB,1,0) ||
           !send_event(ENTER,0,0) || !typing) goto error;
        port_message=(PortMessage){.length=6,.data="status"};
        if(!send_event(TEXT_EVENT,0,0) || !send_event(ENTER,0,0) || !send_event(BACK,0,0) || typing) goto error;
        if(!send_event(TAB,-1,0) || !send_event(ENTER,0,0) ||
           !send_event(TAB,-1,0) || !send_event(ENTER,0,0) || !typing) goto error;
        port_message=(PortMessage){.length=6,.data="ABC123"};
        if(!send_event(TEXT_EVENT,0,0) || !send_event(ENTER,0,0) || typing || !send_event(HOME,0,0)) goto error;
        if(!SDL_SetWindowSize(window,960,800) || !SDL_SyncWindow(window) || !resize_view()) goto error;
        running=false;
    }
    Uint64 next=SDL_GetTicks()+2000;
    while(running){
        SDL_Event e;
        if(SDL_WaitEventTimeout(&e,serial_active()?16:cube.process?30:250)){
            if(e.type==SDL_EVENT_QUIT || e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED) break;
            if(e.type==SDL_EVENT_WINDOW_RESIZED || e.type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
               e.type==SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED || e.type==SDL_EVENT_WINDOW_RESTORED){
                if(!SDL_HasEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) && !resize_view()) goto error;
            }
            if(e.type==SDL_EVENT_WINDOW_EXPOSED) present();
            if(e.type==SDL_EVENT_MOUSE_BUTTON_UP && e.button.button==SDL_BUTTON_LEFT){
                if(!resize_view() || !pointer_event(CLICK,e.button.x,e.button.y)) goto error;
            }
            if(e.type==SDL_EVENT_MOUSE_MOTION){
                // Collapse motion bursts without discarding button events.
                if(!SDL_HasEvent(SDL_EVENT_MOUSE_MOTION) &&
                   !pointer_event(MOVE,e.motion.x,e.motion.y)) goto error;
            }
            if(typing && e.type==SDL_EVENT_TEXT_INPUT){
                size_t n=strlen(e.text.text);
                port_message=(PortMessage){.length=(int)SDL_min(n,sizeof(port_message.data))};
                memcpy(port_message.data,e.text.text,port_message.length);
                if(!send_event(TEXT_EVENT,0,0)) goto error;
            }
            if(e.type==SDL_EVENT_KEY_DOWN && (!e.key.repeat || (typing && e.key.key==SDLK_BACKSPACE))){
                int key=e.key.key;
                if(key==SDLK_F11) SDL_SetWindowFullscreen(window,!(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN));
                int command=typing && key==SDLK_BACKSPACE?ERASE_CHAR:
                            key==SDLK_TAB ? TAB : key==SDLK_RETURN || key==SDLK_KP_ENTER || (!typing && key==SDLK_SPACE) ? ENTER :
                            key==SDLK_ESCAPE ? BACK : 0;
                if(command && !send_event(command,(e.key.mod & SDL_KMOD_SHIFT)?-1:1,0)) goto error;
            }
        }
        if(port_changed){
            port_changed=false;
            if(!send_event(PORT_EVENT,0,port_error)) goto error;
        }
        if(serial_active()){
            char burst[1440];
            int n=serial_read(burst,sizeof(burst));
            if(n<0){
                int error_code=native_error();
                serial_close();
                port_message=(PortMessage){.kind=PORT_LOST};
                if(!send_event(PORT_EVENT,0,error_code)) goto error;
            }
            for(int i=0;i<n;){
                int len=SDL_min(n-i,(int)sizeof(port_message.data));
                port_message=(PortMessage){.kind=PORT_DATA,.length=len};
                memcpy(port_message.data,burst+i,len);
                i+=len;
                if(!send_event(PORT_EVENT,i<n,0)) goto error;
            }
        }
        if(restore){ restore=false; show(); if(!send_event(HOME,0,0)) goto error; }
        if(SDL_GetTicks()>=next){
            if(watch_child && !send_event(CHILD_POLL,0,0)) goto error;
            int mask=inventory();
            if(mask!=devices){
                if(cube.report.state!=DFU_IDLE) cube_finish(&cube,DFU_STALE);
                devices=mask;
                if(!send_event(USB,0,0)) goto error;
            }
            next=SDL_GetTicks()+2000;
        }
        if(worker && SDL_GetThreadState(worker)==SDL_THREAD_COMPLETE){
            SDL_WaitThread(worker,NULL);
            worker=NULL;
            if(!send_event(KIT_EVENT,0,0)) goto error;
        }
        if(cube_poll(&cube) || cube_changed){
            cube_changed=false;
            if(!send_event(CUBE_EVENT,0,0)) goto error;
        }
    }
    serial_close();
    if(cube.process) cube_finish(&cube,DFU_STALE);
    send_event(STOP,0,0);
    if(worker) SDL_WaitThread(worker,NULL);
    if(tray) SDL_DestroyTray(tray);
    if(hand) SDL_DestroyCursor(hand);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
error:
    send_event(STOP,stage,native_error());
    fprintf(stderr,"Polygon desktop error: %s\n",SDL_GetError());
    serial_close();
    if(worker) SDL_WaitThread(worker,NULL);
    if(cube.process) cube_finish(&cube,DFU_STALE);
    SDL_Quit();
    return 1;
}
