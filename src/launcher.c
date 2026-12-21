#define _COSMO_SOURCE
#include <cosmo.h>
#include <libc/dce.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define CLAY_IMPLEMENTATION
#include "clay.h"
#include "wire.h"

extern Frame frame;
static View view={{1000,684},{1000,684}};
void paint_init(void);
void paint(Clay_RenderCommandArray,View);
int snapshot(const char *path);

typedef struct {
    const char *vendor,*name,*line1,*line2,*windows,*linux_path;
    int image;
} Tool;
static const Tool tools[]={
    {"MIV ELECTRONICS","BlueEye Toolbox","Configure BLE sensors and update","firmware over USB or Bluetooth.",
     "tools/windows/blueeye/BlueEye-Toolbox-WPF.exe",NULL,3},
    {"POLYGON","Modbus Bridge","Read live values and configure","bridge point tables.",
     "tools/windows/modbus/Polygon Device Configurator.exe","tools/linux/modbus/modbus-configurator",1},
    {"SYNETICA","Synetica Firmware","Identify the enLink model and","match its sensor module.",NULL,NULL,2},
    {"POLYGON","Multisensor Firmware","Review the US image and","commissioning requirements.",NULL,NULL,4}
};
static const char *target(int i){return IsWindows()?tools[i].windows:tools[i].linux_path;}
static bool available(int i){
    const char *path=target(i);
    return path && access(path,IsWindows()?F_OK:X_OK)==0;
}
static bool blueeye_files(void){
    static const char *files[]={
        "tools/windows/blueeye/tools/adafruit-nrfutil.exe",
        "tools/windows/blueeye/tools/nrfutil.exe",
        "tools/windows/blueeye/firmware/firmware.zip",
        "tools/windows/blueeye/BlueEyeOFA_V2_QR.lbx"
    };
    for(int i=0;i<4;i++) if(access(files[i],R_OK)) return false;
    return true;
}
static const char *status(int i){
    if(i>1) return "Read only";
    if(!target(i)) return "Windows only";
    if(i==0 && available(0) && !blueeye_files()) return "Incomplete";
    return available(i)?"Bundled":"Not bundled";
}
static char message[180];
static int children[4];
static int terminal_pid;
static KitReport kit;
static const char *terminal_path(void){
    if(IsWindows()) return "tools/windows/putty/putty.exe";
    if(!access("tools/linux/putty/putty",X_OK)) return "tools/linux/putty/putty";
    return "/usr/bin/putty";
}
static bool terminal_present(void){
    return !access(terminal_path(),IsWindows()?F_OK:X_OK);
}
static int start_tool(const char *path,int *child,const char *option){
    char folder[PATH_MAX],exe[PATH_MAX];
    if(!realpath(path,exe)) return errno;
    strcpy(folder,exe);
    char *slash=strrchr(folder,'/');
    if(!slash) return EINVAL;
    *slash=0;
    // The Windows spawn backend cannot apply addchdir_np. The core has
    // one thread, so change directory only across the spawn itself.
    char home[PATH_MAX];
    if(!getcwd(home,sizeof(home)) || chdir(folder)) return errno;
    int rc=posix_spawn(child,exe,NULL,NULL,(char *[]){exe,(char *)option,NULL},environ);
    if(chdir(home)){perror("Lost kit directory");exit(1);}
    return rc;
}

enum { LIBRARY=1, DEVICES, SETUP, MINIMIZE, SIMULATE, REFRESH, DETAILS, OFFLINE,
       FAMILIES, VARIANTS, REVIEW, RECHECK, PREFLIGHT, LIST_DFU, FIND_AGAIN,
       SERIAL_SETUP, OPEN_TERMINAL, VERIFY_KIT,
       TOOL=20, FAMILY=30, MATCH=40, DEMO_NONE=60, DEMO_MANY, DEMO_EXPIRE, DEMO_FAILED };
static struct {
    int page,device,focus,selected;
    bool simulation,tray,testing;
    int controls[24],count;
} ui={.page=LIBRARY};

static const Clay_Color ink={18,43,71,255},sub={73,96,121,255},brand={0,104,164,255},
    paper={255,255,255,255},canvas={241,246,250,255},edge={212,224,234,255},
    tint={226,242,252,255},green={0,116,90,255},orange={156,83,20,255};
#define GROW CLAY_SIZING_GROW(0)
#define FIX(w) CLAY_SIZING_FIXED(w)
#define CENTER {.x=CLAY_ALIGN_X_CENTER,.y=CLAY_ALIGN_Y_CENTER}
#define MIDDLE {.y=CLAY_ALIGN_Y_CENTER}
#define DOWN .layoutDirection=CLAY_TOP_TO_BOTTOM
#define PANEL(w,h) CLAY_AUTO_ID({.layout={.sizing={w,h},.padding=CLAY_PADDING_ALL(1)},.backgroundColor=edge,.cornerRadius=CLAY_CORNER_RADIUS(13)})

static void label(const char *s,int size,bool bold,Clay_Color color){
    Clay_String text={false,(int)strlen(s),s};
    CLAY_TEXT(text,{.fontId=bold,.fontSize=size,.textColor=color,.wrapMode=CLAY_TEXT_WRAP_NONE});
}
static void spacer(void){CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(1)}}}){}}
static void gap(int h){CLAY_AUTO_ID({.layout={.sizing={FIX(1),FIX(h)}}}){}}
static void image(int i,int w,int h){
    static int images[]={0,1,2,3,4,5,6,7,8,9};
    CLAY_AUTO_ID({.layout={.sizing={FIX(w),FIX(h)}},.image={.imageData=&images[i]}}){}
}
enum { PLAIN, PRIMARY, SECONDARY };
static void button(int id,const char *s,int w,int style){
    ui.controls[ui.count++]=id;
    bool hot=ui.focus==id;
    bool active=id==ui.page;
    Clay_Color fill=style==PRIMARY?brand:active||hot?tint:style==SECONDARY?canvas:paper;
    Clay_Color text=style==PRIMARY?paper:hot||active||style==SECONDARY?brand:sub;
    CLAY(CLAY_IDI("action",id),{.layout={.sizing={FIX(w),FIX(36)},.padding=CLAY_PADDING_ALL(2)},
            .backgroundColor=hot?brand:fill,.cornerRadius=CLAY_CORNER_RADIUS(8)}){
        CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childAlignment=CENTER},
              .backgroundColor=hot&&style==PRIMARY?ink:fill,.cornerRadius=CLAY_CORNER_RADIUS(6)}){
            label(s,16,true,text);
        }
    }
}
static void card(int i){
    const Tool *t=&tools[i];
    float side=smaller(208,smaller((view.layout.w-700)*.47f,(view.layout.h-380)*.45f));
    if(view.layout.h>view.layout.w/.86f) side=smaller(172,(view.layout.h-510)*.24f);
    PANEL(GROW,GROW){
        CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.padding={22,15,16,16},.childAlignment=MIDDLE},
                      .backgroundColor=paper,.cornerRadius=CLAY_CORNER_RADIUS(12)}){
            CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childGap=2,DOWN}}){
                label(t->vendor,13,true,brand);
                label(t->name,23,true,ink);
                gap(1);
                label(t->line1,17,false,sub);
                label(t->line2,17,false,sub);
                CLAY_AUTO_ID({.layout={.sizing={FIX(1),GROW}}}){}
                CLAY_AUTO_ID({.layout={.childGap=14,.childAlignment=MIDDLE}}){
                    bool ok=available(i);
                    button(TOOL+i,i==2?"Identify":i==3?"Review":ok&&!ui.simulation?"Open":"Details",
                           96,i>=2||(ok&&!ui.simulation)?PRIMARY:SECONDARY);
                    if(i==1 && ok && !ui.simulation) button(OFFLINE,"Offline",84,SECONDARY);
                    label(status(i),15,true,ok?green:sub);
                }
            }
            image(t->image,side,side);
        }
    }
}
static int mask(void){return ui.simulation?STM:ui.device;}
static const char *summary(void){
    int m=mask();
    if(ui.simulation) return "Simulated STM32 device  /  0483:5740";
    if(m&FAILED) return "USB inventory unavailable";
    if(!m) return "No matching USB hardware";
    if(m==STM) return "Shared STM32 device  /  0483:5740";
    if(m==DFU) return "STM32 USB bootloader  /  0483:DF11";
    if(m==NORDIC) return "Nordic dongle candidate";
    if(m==FTDI) return "FTDI adapter  /  0403:6001";
    return "Multiple USB families detected";
}
static void row(const char *title,const char *copy,int id,const char *action){
    PANEL(GROW,FIX(83)){
        CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.padding={22,18,0,0},.childAlignment=MIDDLE},
              .backgroundColor=paper,.cornerRadius=CLAY_CORNER_RADIUS(12)}){
            CLAY_AUTO_ID({.layout={.childGap=2,DOWN}}){
                label(title,19,true,ink);
                label(copy,16,false,sub);
            }
            spacer();
            if(id) button(id,action,144,SECONDARY);
        }
    }
}
#include "terminal.h"
enum { REHEARSE=90, SAMPLE_CODE, CLEAR_CODE, VALIDATE_CODE, KEEP_ID, NEW_ID,
       RUN_DEMO, FAIL_DEMO, DROP_DEMO, RETRY_DEMO, PREVIOUS_STEP };
#include "firmware.h"
#include "rehearsal.h"
static void kit_status(void){
    static char detail[150];
    Clay_Color color=sub;
    const char *title="Check this USB copy";
    const char *text="Compare packaged files with the SHA-256 list.";
    switch(kit.state){
        case KIT_BUSY: title="Checking files...";text="You can continue using the launcher.";break;
        case KIT_GOOD:
            snprintf(detail,sizeof(detail),"%d files matched",kit.checked);
            title=detail;text="All listed files passed the last check.";color=green;break;
        case KIT_CHANGED:case KIT_MISSING:
            snprintf(detail,sizeof(detail),"%d issues  /  First %s",kit.errors,kit.state==KIT_MISSING?"missing or unreadable":"changed");
            title=detail;text=kit.path;color=orange;break;
        case KIT_INVALID: title="Missing or invalid SHA256SUMS";text="Restore a complete copy of the kit.";color=orange;break;
        case KIT_UNAVAILABLE: title="Check unavailable";text="Restart the launcher and try again.";color=orange;break;
    }
    CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(40)},.childAlignment=MIDDLE,.childGap=12}}){
        label(title,16,true,color);
        label(text,15,false,sub);
        spacer();
        if(kit.state!=KIT_BUSY) button(VERIFY_KIT,kit.state?"Check again":"Verify files",128,PRIMARY);
    }
}
static void content(void){
    CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(40)},.childAlignment=MIDDLE}}){
        label(ui.page==LIBRARY?"Tool library":ui.page==DEVICES?"Devices":
              ui.page==DETAILS?tools[ui.selected].name:ui.page==SETUP?"Portable kit":
              ui.page==PREFLIGHT?"USB DFU check":
              ui.page==SERIAL_SETUP?"Serial setup":ui.page==CONSOLE?"Serial terminal":
              ui.page==REHEARSE?"Multisensor rehearsal":
              ui.page==FAMILIES?"Identify your enLink":ui.page==VARIANTS?family_names[family]:
              variants[selection].label,30,true,ink);
        spacer();
        if(ui.page==LIBRARY) button(CONSOLE,"Terminal",118,SECONDARY);
        if(ui.page==LIBRARY||ui.page==DEVICES)
            button(SIMULATE,ui.simulation?"End simulation":"Simulate USB",144,ui.simulation?PRIMARY:PLAIN);
        else if(ui.page==CONSOLE) button(terminal_origin==LIBRARY?REFRESH:SERIAL_SETUP,
            terminal_origin==LIBRARY?"Back to tools":"Serial setup",144,SECONDARY);
        else if(ui.page==REHEARSE) button(PREVIOUS_STEP,practice.step?"Previous":"Back to image",150,SECONDARY);
        else if(ui.page==PREFLIGHT || ui.page==SERIAL_SETUP) button(RECHECK,"Back to image",150,SECONDARY);
        else {
            if(ui.page==REVIEW && family!=MULTI) button(FAMILY+family,"Change model",138,SECONDARY);
            else button(REFRESH,"Back to tools",138,PLAIN);
            if(ui.page==VARIANTS || (ui.page==REVIEW && family!=MULTI)) button(TOOL+2,"All families",126,PLAIN);
        }
    }
    if(ui.page==LIBRARY){
        PANEL(GROW,FIX(68)){
            CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.padding={20,16,0,0},.childAlignment=MIDDLE,.childGap=14},
                        .backgroundColor=paper,.cornerRadius=CLAY_CORNER_RADIUS(12)}){
                CLAY_AUTO_ID({.layout={.sizing={FIX(40),FIX(36)},.childAlignment=CENTER},.backgroundColor=tint,
                              .cornerRadius=CLAY_CORNER_RADIUS(8)}){label("USB",14,true,brand);}
                CLAY_AUTO_ID({.layout={DOWN}}){
                    label(summary(),18,true,ink);
                    label(mask()?"Confirm the model before selecting a tool.":"Connect hardware or choose a tool below.",15,false,sub);
                }
                spacer();
                button(DETAILS,mask()?"Review devices":"View devices",144,SECONDARY);
            }
        }
        if(view.layout.w<view.layout.h*.86f){
            for(int i=0;i<4;i++) card(i);
        }else{
            for(int i=0;i<4;i+=2){
                CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childGap=16}}){card(i);card(i+1);}
            }
        }
    }else if(ui.page==DEVICES){
        label(summary(),21,true,ui.simulation?orange:ink);
        if(!mask()) row("USB discovery","Watching for STM32, Nordic dongle and FTDI identifiers. Serial ports stay closed.",0,NULL);
        if(mask()==FAILED) row("Discovery failed","Verify USB permissions or select a tool manually.",0,NULL);
        if(mask()&STM){
            row("Modbus Bridge","If the label says Modbus Bridge, use the configurator.",TOOL+1,ui.simulation?"View details":"Modbus");
        }
        if(mask()&DFU)
            row("STM32 USB DFU","Bootloader detected. For Synetica, choose the model before scanning.",TOOL+2,"Synetica");
        else if(mask()&STM)
            row("Other enLink device","An IAQ Plus can use the same USB ID. Confirm the exact model before programming.",TOOL+2,"Synetica");
        if(mask()&NORDIC) row("Nordic USB device","A compatible dongle may be present. Check the adapter before opening BlueEye.",TOOL,"BlueEye");
        if(mask()&FTDI) row("FTDI USB adapter","This identifies an adapter. Select the downstream device in the configurator.",REFRESH,"All tools");
        if(ui.simulation) label("Example only. End the simulation to return to live discovery.",16,true,orange);
    }else if(ui.page==SETUP){
        for(int i=0;i<4;i++){
            const char *p=target(i);
            row(tools[i].name,p?p:i==0?"The current WPF release requires Windows.":
                i==2?"enLink 7.17  /  915H  /  Model and sensor guide":"US 0.16.6  /  Firmware review",TOOL+i,status(i));
        }
        kit_status();
    }else if(ui.page==FAMILIES) family_view();
    else if(ui.page==VARIANTS) variant_view();
    else if(ui.page==REVIEW) review_view();
    else if(ui.page==PREFLIGHT) preflight_view();
    else if(ui.page==SERIAL_SETUP) serial_view();
    else if(ui.page==CONSOLE) console_view();
    else if(ui.page==REHEARSE) practice_view();
    else{
        int i=ui.selected;
        row("Availability",status(i),0,NULL);
        row("Package",target(i)?target(i):"BlueEye requires Windows BLE and WPF.",0,NULL);
        const char *notes[]={"Keep the firmware and tools folders together. Bootloader work also requires J-Link and nrfjprog.",
            "Select the device inside the configurator. Firmware updates are outside this integration."};
        row("Before use",notes[i],0,NULL);
        if(i==1 && available(i) && !ui.simulation)
            row("Offline mode","Explore the configurator without opening any hardware ports.",OFFLINE,"Open offline");
        if(i==0 && available(i))
            row("Supporting files",blueeye_files()?"Firmware ZIP, both DFU utilities and QR template found.":"Missing firmware ZIP, DFU utility or QR template. Restore the complete package.",0,NULL);
    }
}
static void draw(void){
    ui.count=0;
    Clay_SetLayoutDimensions((Clay_Dimensions){view.layout.w,view.layout.h});
    Clay_BeginLayout();
    CLAY(CLAY_ID("window"),{.layout={.sizing={FIX(view.layout.w),FIX(view.layout.h)},DOWN},.backgroundColor=canvas}){
        CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(68)},.padding={26,26,0,0},.childAlignment=MIDDLE,.childGap=9},.backgroundColor=paper}){
            image(0,33,33);
            label("Polygon",21,true,ink);
            label("Operations Tool",20,false,sub);
            spacer();
            button(LIBRARY,"Tools",88,PLAIN);
            button(DEVICES,"Devices",98,PLAIN);
            button(SETUP,"Package",100,PLAIN);
            if(ui.tray) button(MINIMIZE,"To tray",96,SECONDARY);
        }
        CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.padding={28,28,21,23},.childGap=15,DOWN}}){
            content();
        }
        CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(46)},.padding={28,28,0,0},.childAlignment=MIDDLE,.childGap=10},.backgroundColor=paper}){
            Clay_Color color=ui.simulation||(mask()&FAILED)?orange:green;
            CLAY_AUTO_ID({.layout={.sizing={FIX(9),FIX(9)}},.backgroundColor=color,.cornerRadius=CLAY_CORNER_RADIUS(5)}){}
            label(ui.simulation?"Simulation":mask()&FAILED?"Discovery unavailable":"Listening for USB",15,true,color);
            spacer();
            label(message[0]?message:"Ask first",15,false,sub);
            label(IsWindows()?"  /  Windows   /   Portable":"  /  Ubuntu   /   Portable",15,true,sub);
        }
    }
    paint(Clay_EndLayout(0.016f),view);
}
static int hit(int x,int y){
    for(int j=0;j<ui.count;j++){
        int id=ui.controls[j];
        Clay_BoundingBox b=Clay_GetElementData(CLAY_IDI("action",id)).boundingBox;
        if(x>=b.x && x<b.x+b.width && y>=b.y && y<b.y+b.height) return id;
    }
    return 0;
}
static int dispatch(int id){
    message[0]=0;
    ui.focus=0;
    if(id==MINIMIZE) return HIDE;
    if(id==SIMULATE){
        ui.simulation=!ui.simulation;
        ui.page=ui.simulation?DEVICES:LIBRARY;
    }else if(id==REFRESH) ui.page=LIBRARY;
    else if(id==DETAILS) ui.page=DEVICES;
    else if(id>=LIBRARY && id<=SETUP) ui.page=id;
    else if(id==VERIFY_KIT && ui.page==SETUP && kit.state!=KIT_BUSY && !ui.testing){
        kit=(KitReport){.state=KIT_BUSY};
        return CHECK_KIT;
    }else if(id==SERIAL_SETUP && (ui.page==REVIEW || ui.page==CONSOLE) && family!=MULTI) ui.page=SERIAL_SETUP;
    else if(id>=CONSOLE && id<=NEWER_OUTPUT) return console_action(id);
    else if(id>=REHEARSE && id<=PREVIOUS_STEP) practice_action(id);
    else if(id==OPEN_TERMINAL && ui.page==SERIAL_SETUP && terminal_present() && !ui.simulation && !ui.testing){
        if(terminal_pid) strcpy(message,"PuTTY is already open");
        else if(start_tool(terminal_path(),&terminal_pid,NULL)){
            terminal_pid=0;
            strcpy(message,"Could not start PuTTY");
        }else strcpy(message,"PuTTY opened  /  Select Serial");
    }else if(ui.page==PREFLIGHT && ui.simulation && id>=DEMO_NONE && id<=DEMO_FAILED){
        const int states[]={DFU_NONE,DFU_MULTIPLE,DFU_STALE,DFU_ERROR};
        report=(DfuReport){.state=states[id-DEMO_NONE]};
    }
    else if((id==PREFLIGHT && ui.page==REVIEW && family!=MULTI) ||
            (id==FIND_AGAIN && ui.page==PREFLIGHT)){
        ui.page=PREFLIGHT;
        report=(DfuReport){0};
        if(!ui.simulation && !ui.testing) return FIND_CUBE;
    }else if(id==LIST_DFU && ui.page==PREFLIGHT && report.state!=DFU_BUSY){
        if(ui.simulation){
            report=(DfuReport){.state=DFU_SINGLE,.count=1,.index="USB1",.serial="DEMO1234"};
        }else if(!ui.testing && report.source>=CUBE_INSTALLED && report.source<=CUBE_CUSTOM){
            report.state=DFU_BUSY;
            return SCAN_USB;
        }
    }else if(firmware_action(id)) return 0;
    else if(id==OFFLINE || (id>=TOOL && id<TOOL+2)){
        int i=id==OFFLINE?1:id-TOOL;
        if(ui.page==SETUP || !available(i) || ui.simulation || ui.testing){
            ui.selected=i; ui.page=DETAILS;
            if(ui.simulation) strcpy(message,"Exit simulation to open real tools");
        }else{
            int err=0;
            if(children[i]) strcpy(message,"This tool is already open");
            else if((err=start_tool(target(i),&children[i],id==OFFLINE?"--offline":NULL))) {
                children[i]=0;
                snprintf(message,sizeof(message),"Could not launch: %.42s",strerror(err));
            }else snprintf(message,sizeof(message),"Started %s",tools[i].name);
        }
    }
    return 0;
}
static int update(Request q){
    static bool tab_focus;
    int previous=ui.page;
    ui.tray=q.tray;
    int flags=PAINT;
    int old=ui.device;
    ui.device=q.devices;
    if(q.event==KIT_EVENT){
        kit=q.kit;
        kit.path[sizeof(kit.path)-1]=0;
        if(ui.page!=SETUP) strcpy(message,kit.state==KIT_GOOD?"Kit check passed":"Check Package for file issues");
    }
    if(terminal_pid && waitpid(terminal_pid,NULL,WNOHANG)==terminal_pid){
        terminal_pid=0;
        strcpy(message,"PuTTY closed");
    }
    if(!ui.simulation && ui.page==PREFLIGHT && (q.event==CUBE_EVENT || q.event==USB)){
        report=q.cube;
        report.version[sizeof(report.version)-1]=0;
        report.index[sizeof(report.index)-1]=0;
        report.serial[sizeof(report.serial)-1]=0;
    }
    for(int j=0;j<4;j++) if(children[j] && waitpid(children[j],NULL,WNOHANG)==children[j]) {
        children[j]=0;
        snprintf(message,sizeof(message),"%s closed",tools[j].name);
    }
    if(q.event==PORT_EVENT){
        port_response(q.port);
        if(q.port.kind==PORT_DATA && q.x) flags=0;
    }else if(q.event==TEXT_EVENT || q.event==ERASE_CHAR){
        tab_focus=false;
        ui.focus=0;
        if(ui.page==REHEARSE && practice.step==SCAN_LABEL){
            if(q.event==ERASE_CHAR && practice.code[0]) practice.code[strlen(practice.code)-1]=0;
            else if(q.event==TEXT_EVENT)
                for(int i=0;i<q.port.length && i<(int)sizeof(q.port.data);i++) type_code(q.port.data[i]);
        }else if(ui.page==CONSOLE && can_type()){
            size_t n=strlen(console.input);
            if(q.event==ERASE_CHAR && n) console.input[n-1]=0;
            if(q.event==TEXT_EVENT) for(int i=0;i<q.port.length && i<(int)sizeof(q.port.data);i++){
                char c=q.port.data[i];
                if(c>=32 && c<127 && n+1<sizeof(console.input)) console.input[n++]=c;
                else console.rejected=true;
            }
        }
    }else if(q.event==MOVE){
        int id=hit(q.x,q.y);
        tab_focus=false;
        flags=(id!=ui.focus?PAINT:0)|(id?HAND:0);
        ui.focus=id;
    }else if(q.event==TAB && ui.count){
        tab_focus=true;
        int j=0;
        while(j<ui.count && ui.controls[j]!=ui.focus) j++;
        if(j==ui.count && q.x>=0) j=-1;
        ui.focus=ui.controls[(j+(q.x<0?-1:1)+ui.count)%ui.count];
    }else if(q.event==CLICK || q.event==ENTER){
        int id=q.event==CLICK?hit(q.x,q.y):ui.focus;
        if(q.event==ENTER && !tab_focus){
            if(ui.page==CONSOLE && can_type()) id=SEND_LINE;
            if(ui.page==REHEARSE) id=practice.step==SCAN_LABEL?VALIDATE_CODE:0;
        }
        tab_focus=false;
        flags|=dispatch(id);
    }else if(q.event==HOME) dispatch(LIBRARY);
    else if(q.event==BACK) dispatch(ui.page==CONSOLE?terminal_origin:ui.page==REHEARSE?PREVIOUS_STEP:
        ui.page==PREFLIGHT || ui.page==SERIAL_SETUP?RECHECK:ui.page==REVIEW && family!=MULTI?FAMILY+family:ui.page==VARIANTS?TOOL+2:LIBRARY);
    else if(q.event==USB && !ui.simulation && (ui.device & ~old & USB_FAMILIES)){
        if(ui.page==FAMILIES || ui.page==VARIANTS || ui.page==REVIEW || ui.page==PREFLIGHT || ui.page==SERIAL_SETUP ||
           ui.page==CONSOLE || ui.page==REHEARSE)
            strcpy(message,"USB change  /  See Devices");
        else dispatch(DEVICES);
        flags|=ALERT;
    }
    if(previous==CONSOLE && (ui.page!=CONSOLE || (flags&HIDE))){
        if(!console.demo) flags|=port_action(PORT_CLOSE);
        memset(&console,0,sizeof(console));
        if(ui.page==CONSOLE) ui.page=terminal_origin;
    }
    if(previous==REHEARSE && (ui.page!=REHEARSE || (flags&HIDE))) reset_practice();
    if((ui.page==CONSOLE && can_type()) || (ui.page==REHEARSE && practice.step==SCAN_LABEL))
        flags|=TEXT_MODE;
    if(flags&PAINT) draw();
    return flags;
}
static void clay_error(Clay_ErrorData d){
    fprintf(stderr,"Layout: %.*s\n",d.errorText.length,d.errorText.chars);
    exit(1);
}
#include "session.h"
