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
    {"MIV ELECTRONICS","BlueEye Toolbox","Configure BLE sensors or update","firmware over USB or Bluetooth.",
     "tools/windows/blueeye/BlueEye-Toolbox-WPF.exe",NULL,3},
    {"POLYGON","Modbus Bridge","Read live values or edit the","bridge point table.",
     "tools/windows/modbus/Polygon Device Configurator.exe","tools/linux/modbus/modbus-configurator",1},
    {"SYNETICA","Synetica Firmware","Match an enLink sensor to","its 915H firmware.",NULL,NULL,2},
    {"POLYGON","Multisensor Firmware","Check the US image or rehearse","a barcode-based job.",NULL,NULL,4}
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
enum Availability { BUNDLED, INSTALLED, INCOMPLETE, MISSING, WINDOWS_ONLY };
static const char *availability[]={"Bundled","Installed","Incomplete","Not bundled","Windows only"};
static enum Availability tool_status(int i){
    if(!target(i)) return WINDOWS_ONLY;
    if(!available(i)) return MISSING;
    return i==0 && !blueeye_files()?INCOMPLETE:BUNDLED;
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
#include "diagnostics.h"
static int start_tool(const char *path,int *child,const char *option){
    char folder[PATH_MAX],exe[PATH_MAX];
    trace_event("tool.start target=%s mode=%s",path,option?"offline":"normal");
    if(!realpath(path,exe)){trace_event("tool.resolve_error errno=%d",errno);return errno;}
    strcpy(folder,exe);
    char *slash=strrchr(folder,'/');
    if(!slash) return EINVAL;
    *slash=0;
    // The Windows spawn backend cannot apply addchdir_np. The core has
    // one thread, so change directory only across the spawn itself.
    char home[PATH_MAX];
    if(!getcwd(home,sizeof(home)) || chdir(folder)){trace_event("tool.cwd_error errno=%d",errno);return errno;}
    int rc=posix_spawn(child,exe,NULL,NULL,(char *[]){exe,(char *)option,NULL},environ);
    if(chdir(home)){trace_event("tool.restore_error errno=%d",errno);perror("Lost kit directory");exit(1);}
    trace_event("tool.spawn result=%d pid=%d",rc,rc?0:*child);
    return rc;
}

enum { LIBRARY=1, DEVICES, SETUP, MINIMIZE, SIMULATE, REFRESH, DETAILS, OFFLINE,
       FAMILIES, VARIANTS, REVIEW, RECHECK, PREFLIGHT, LIST_DFU, FIND_AGAIN,
       SERIAL_SETUP, OPEN_TERMINAL, VERIFY_KIT, GO_BACK,
       TOOL=20, FAMILY=30, MATCH=40, DEMO_NONE=60, DEMO_MANY, DEMO_EXPIRE, DEMO_FAILED,
       CONSOLE=70, SUPPORT=110, EXPORT_LOG, EXPORT_ALL };
static struct {
    int page,device,focus,selected,origin;
    bool simulation,tray,testing;
    int controls[24],count;
} ui={.page=LIBRARY,.origin=LIBRARY};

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
    int section=ui.page==SUPPORT?SETUP:ui.page==DETAILS?ui.origin:
        ui.page==DEVICES || ui.page==SETUP || ui.page==CONSOLE?ui.page:LIBRARY;
    bool active=id==section;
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
            CLAY_AUTO_ID({.layout={.sizing={GROW,CLAY_SIZING_GROW(0,190)},.childGap=2,DOWN}}){
                label(t->vendor,13,true,brand);
                label(t->name,view.layout.w>=1100?26:23,true,ink);
                gap(1);
                label(t->line1,17,false,sub);
                label(t->line2,17,false,sub);
                CLAY_AUTO_ID({.layout={.sizing={FIX(1),GROW}}}){}
                CLAY_AUTO_ID({.layout={.childGap=14,.childAlignment=MIDDLE}}){
                    enum Availability state=i<2?tool_status(i):MISSING;
                    bool ok=(state==BUNDLED || state==INCOMPLETE) && !ui.simulation;
                    if(state!=WINDOWS_ONLY) button(TOOL+i,i==2?"Identify model":i==3?"Review image":ok?"Open":"Details",
                           i>=2?144:96,i>=2||ok?PRIMARY:SECONDARY);
                    if(i==1 && ok) button(OFFLINE,"Offline",96,SECONDARY);
                    if(i<2 && state!=BUNDLED) label(availability[state],15,true,orange);
                }
            }
            image(t->image,side,side);
        }
    }
}
static int mask(void){return ui.simulation?STM:ui.device;}
static const char *summary(void){
    int m=mask();
    if(ui.simulation) return "Shared STM32 USB ID  /  0483:5740";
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
       RUN_DEMO, FAIL_DEMO, DROP_DEMO, PREVIOUS_STEP };
#include "firmware.h"
#include "rehearsal.h"
static enum Availability image_status(int tool){
    int found=0,total=0;
    for(int i=0;i<NIMAGES;i++){
        if((variants[i].family==MULTI)!=(tool==3)) continue;
        total++;
        if(!access(kit_files[i].path,R_OK)) found++;
    }
    return found==total?BUNDLED:found?INCOMPLETE:MISSING;
}
static void kit_view(void){
    const char *info[]={"BLE sensors and updates","Live and offline modes",
        "enLink 7.17  /  915H","0.16.6  /  US","External serial terminal"};
    PANEL(GROW,FIX(352)){
        CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.padding={22,22,10,10},DOWN},
                      .backgroundColor=paper,.cornerRadius=CLAY_CORNER_RADIUS(12)}){
            for(int i=0;i<5;i++){
                enum Availability state=i<2?tool_status(i):i<4?image_status(i):
                    !terminal_present()?MISSING:terminal_path()[0]=='/'?INSTALLED:BUNDLED;
                CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childAlignment=MIDDLE,.childGap=14}}){
                    CLAY_AUTO_ID({.layout={.sizing={FIX(228),GROW},.childAlignment=MIDDLE}}){
                        label(i==4?"PuTTY":tools[i].name,19,true,ink);
                    }
                    label(info[i],16,false,sub);
                    spacer();
                    if(i<2 && state!=WINDOWS_ONLY) button(TOOL+i,"Details",88,SECONDARY);
                    CLAY_AUTO_ID({.layout={.sizing={FIX(118),GROW},.childAlignment=CENTER}}){
                        label(availability[state],16,true,state==BUNDLED || state==INSTALLED?green:sub);
                    }
                }
                if(i<4) CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(1)}},.backgroundColor=edge}){}
            }
        }
    }
    static char detail[150];
    Clay_Color color=sub;
    const char *title, *text="";
    switch(kit.state){
        case KIT_BUSY: title="Checking files...";break;
        case KIT_GOOD:
            snprintf(detail,sizeof(detail),"%d files matched SHA256SUMS",kit.checked);
            title=detail;color=green;break;
        case KIT_CHANGED:case KIT_MISSING:
            snprintf(detail,sizeof(detail),"%d issues  /  First %s",kit.errors,kit.state==KIT_MISSING?"missing or unreadable":"changed");
            title=detail;text=kit.path;color=orange;break;
        case KIT_INVALID: title="Missing or invalid SHA256SUMS";text="Restore a complete copy of the kit.";color=orange;break;
        case KIT_UNAVAILABLE: title="Check unavailable";text="Restart the launcher and try again.";color=orange;break;
        default: return;
    }
    CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(62)},.childGap=3,DOWN}}){
        label(title,17,true,color);
        if(*text) label(text,15,false,sub);
    }
}
static int parent_action(void){
    if(ui.page==SUPPORT) return SETUP;
    if(ui.page==CONSOLE) return terminal_origin;
    if(ui.page==REHEARSE) return PREVIOUS_STEP;
    if(ui.page==PREFLIGHT || ui.page==SERIAL_SETUP) return RECHECK;
    if(ui.page==REVIEW && family!=MULTI) return FAMILY+family;
    if(ui.page==VARIANTS) return TOOL+2;
    if(ui.page==DETAILS || ui.page==FAMILIES || ui.page==REVIEW) return ui.origin;
    return LIBRARY;
}
static void content(void){
    CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(40)},.childAlignment=MIDDLE}}){
        label(ui.page==SUPPORT?"Diagnostics":ui.page==LIBRARY?"Tool library":ui.page==DEVICES?"Devices":
              ui.page==DETAILS?tools[ui.selected].name:ui.page==SETUP?"Portable kit":
              ui.page==PREFLIGHT?"USB DFU check":
              ui.page==SERIAL_SETUP?"Serial setup":ui.page==CONSOLE?"Serial terminal":
              ui.page==REHEARSE?"Multisensor rehearsal":
              ui.page==FAMILIES?"Identify your enLink":ui.page==VARIANTS?family_names[family]:
              variants[selection].label,30,true,ink);
        spacer();
        if(ui.page==DEVICES && !ui.simulation) button(SIMULATE,"Simulate USB",144,PLAIN);
        else if(ui.page==SETUP){
            CLAY_AUTO_ID({.layout={.childGap=12}}){
                button(SUPPORT,"Diagnostics",125,PLAIN);
                if(kit.state!=KIT_BUSY) button(VERIFY_KIT,kit.state?"Check again":"Verify files",128,PRIMARY);
            }
        }else if(ui.page==SUPPORT) button(GO_BACK,"Back to kit",138,PLAIN);
        else if(ui.page==CONSOLE && terminal_origin==SERIAL_SETUP)
            button(SERIAL_SETUP,"Serial setup",144,PLAIN);
        else if(ui.page>SETUP && ui.page!=CONSOLE)
            button(GO_BACK,ui.page==REHEARSE && practice.step?"Previous step":
                ui.page==VARIANTS?"All families":ui.page==REVIEW && family!=MULTI?"Change model":
                parent_action()==RECHECK || ui.page==REHEARSE?"Back to image":
                ui.origin==DEVICES?"Back to devices":ui.origin==SETUP?"Back to kit":"Back to tools",150,PLAIN);
    }
    if(ui.page==LIBRARY){
        if(view.layout.w<view.layout.h*.86f){
            for(int i=0;i<4;i++) card(i);
        }else{
            for(int i=0;i<4;i+=2){
                CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childGap=16}}){card(i);card(i+1);}
            }
        }
    }else if(ui.page==DEVICES){
        label(summary(),21,true,ui.simulation?orange:ink);
        if(!mask()) row("USB discovery","Connect an STM32 device, Nordic dongle or FTDI adapter.",0,NULL);
        if(mask()&FAILED) row("Discovery failed","Check USB permissions or open a tool manually.",0,NULL);
        if(mask()&STM)
            row("Modbus Bridge","Check the product label. Some enLink sensors share this USB ID.",TOOL+1,
                ui.simulation || !available(1)?"View details":"Open Modbus");
        if(mask()&DFU)
            row("STM32 bootloader","Confirm the enLink model before scanning for DFU devices.",TOOL+2,"Identify model");
        else if(mask()&STM)
            row("Synetica enLink","For an IAQ Plus, check the model and CO2 module.",TOOL+2,"Identify model");
        if(mask()&NORDIC) row("Nordic USB device",target(0)?"Confirm the adapter is a BlueEye dongle.":
            "BlueEye requires Windows.",target(0)?TOOL:0,
            ui.simulation || !available(0)?"View details":"Open BlueEye");
        if(mask()&FTDI) row("FTDI USB adapter","Check the device connected to the adapter before choosing a tool.",REFRESH,"All tools");
    }else if(ui.page==SETUP) kit_view();
    else if(ui.page==SUPPORT){
        label("Launcher " POLYGON_BUILD "     /     Modbus " MODBUS_BUILD,17,true,brand);
        row("Launcher only","USB detection, tool launches, file checks and serial connection events.",EXPORT_LOG,"Save report");
        row("Launcher + latest Modbus log","May include device IDs, local paths and activity from another session.",EXPORT_ALL,"Include Modbus");
        label("Review the text file before sharing. Nothing is uploaded.",17,true,orange);
        label(support.result[0]?support.result:"Reports are saved beside Polygon.com when writable.",16,true,ink);
        label(support.failed?"Local logging unavailable or incomplete. Check permissions and free space.":
              IsWindows()?"Logs folder: %LOCALAPPDATA%/Polygon/Operations Tool/Logs":
              "Logs folder: $XDG_DATA_HOME/Polygon/Operations Tool/Logs",16,false,sub);
    }
    else if(ui.page==FAMILIES) family_view();
    else if(ui.page==VARIANTS) variant_view();
    else if(ui.page==REVIEW) review_view();
    else if(ui.page==PREFLIGHT) preflight_view();
    else if(ui.page==SERIAL_SETUP) serial_view();
    else if(ui.page==CONSOLE) console_view();
    else if(ui.page==REHEARSE) practice_view();
    else{
        int i=ui.selected;
        row(availability[tool_status(i)],target(i)?target(i):"BlueEye requires Windows.",0,NULL);
        if(i==1 && available(i) && !ui.simulation)
            row("Offline mode","Edit point tables without opening a serial port.",OFFLINE,"Open offline");
        if(i==0 && available(i))
            row("Bootloader updates","Install J-Link and nrfjprog before updating a bootloader.",0,NULL);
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
            button(LIBRARY,"Tools",78,PLAIN);
            button(DEVICES,"Devices",90,PLAIN);
            button(CONSOLE,"Terminal",96,PLAIN);
            button(SETUP,"Kit",62,PLAIN);
            if(ui.tray) button(MINIMIZE,"To tray",88,SECONDARY);
        }
        CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.padding={28,28,21,23},.childGap=15,DOWN}}){
            content();
        }
        CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(46)},.padding={28,28,0,0},.childAlignment=MIDDLE,.childGap=10},.backgroundColor=paper}){
            Clay_Color color=ui.simulation||(mask()&FAILED)?orange:green;
            CLAY_AUTO_ID({.layout={.sizing={FIX(9),FIX(9)}},.backgroundColor=color,.cornerRadius=CLAY_CORNER_RADIUS(5)}){}
            label(ui.simulation?"USB simulation":mask()&FAILED?"Discovery unavailable":
                  !mask()?"Listening for USB":ui.page==DEVICES?"USB connected":summary(),15,true,color);
            if(ui.simulation) button(SIMULATE,"End simulation",138,SECONDARY);
            spacer();
            if(message[0]) label(message,15,false,sub);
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
static const char *page_name(int page);
static int dispatch(int id){
    message[0]=0;
    ui.focus=0;
    if(id==GO_BACK) id=parent_action();
    if(id && id!=SEND_LINE) trace_event("action page=%s id=%d simulation=%d",page_name(ui.page),id,ui.simulation);
    if(id==SUPPORT && ui.page==SETUP){ui.page=SUPPORT;support.result[0]=0;return 0;}
    if((id==EXPORT_LOG || id==EXPORT_ALL) && ui.page==SUPPORT && !ui.testing){
        save_report(id==EXPORT_ALL);
        return 0;
    }
    if(id==MINIMIZE) return HIDE;
    if(id>=TOOL && id<TOOL+4 && ui.page!=VARIANTS)
        ui.origin=ui.page==DEVICES || ui.page==SETUP?ui.page:LIBRARY;
    if(id==SIMULATE){
        ui.simulation=!ui.simulation;
        ui.page=DEVICES;
    }else if(id==REFRESH) ui.page=LIBRARY;
    else if(id>=LIBRARY && id<=SETUP) ui.page=id;
    else if(id==VERIFY_KIT && ui.page==SETUP && kit.state!=KIT_BUSY && !ui.testing){
        trace_event("kit.verify start");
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
            trace_event("dfu.simulation single");
            report=(DfuReport){.state=DFU_SINGLE,.count=1,.index="USB1",.serial="DEMO1234"};
        }else if(!ui.testing && report.source>=CUBE_INSTALLED && report.source<=CUBE_CUSTOM){
            report.state=DFU_BUSY;
            return SCAN_USB;
        }
    }else if(firmware_action(id)) return 0;
    else if(id==OFFLINE || (id>=TOOL && id<TOOL+2)){
        int i=id==OFFLINE?1:id-TOOL;
        if(ui.page==SETUP || !available(i) || ui.simulation || ui.testing){
            trace_event("tool.details tool=%s state=%s",tools[i].name,availability[tool_status(i)]);
            ui.selected=i; ui.page=DETAILS;
            if(ui.simulation) strcpy(message,"Exit simulation to open real tools");
        }else{
            int err=0;
            if(children[i]){trace_event("tool.already_open pid=%d",children[i]);strcpy(message,"This tool is already open");}
            else if((err=start_tool(target(i),&children[i],id==OFFLINE?"--offline":NULL))) {
                children[i]=0;
                snprintf(message,sizeof(message),"Could not launch: %.42s",strerror(err));
            }else snprintf(message,sizeof(message),"Started %s",tools[i].name);
        }
    }
    return 0;
}
static const char *page_name(int page){
    switch(page){
        case LIBRARY: return "library"; case DEVICES: return "devices"; case SETUP: return "kit";
        case SUPPORT: return "diagnostics"; case DETAILS: return "details"; case CONSOLE: return "terminal";
        case FAMILIES: return "synetica"; case VARIANTS: return "model"; case REVIEW: return "image";
        case PREFLIGHT: return "dfu"; case SERIAL_SETUP: return "serial"; case REHEARSE: return "rehearsal";
        default: return "unknown";
    }
}
static void child_result(const char *name,int pid,int status){
    trace_event("tool.exit tool=%s pid=%d status=%#x exit=%d signal=%d",name,pid,status,
        WIFEXITED(status)?WEXITSTATUS(status):-1,WIFSIGNALED(status)?WTERMSIG(status):0);
    snprintf(message,sizeof(message),status?"%s failed. See Kit / Diagnostics":"%s closed",name);
}
static int update(Request q){
    static bool tab_focus;
    int previous=ui.page;
    ui.tray=q.tray;
    int flags=q.event==CHILD_POLL?0:PAINT;
    int old=ui.device;
    ui.device=q.devices;
    if(q.event==START || q.event==RESIZE)
        trace_event("display pixels=%dx%d layout=%dx%d tray=%d",view.pixels.w,view.pixels.h,view.layout.w,view.layout.h,ui.tray);
    if(q.event==START || q.event==USB)
        trace_event("usb mask=%d stm32=%d dfu=%d nordic=%d ftdi=%d failed=%d",q.devices,!!(q.devices&STM),
            !!(q.devices&DFU),!!(q.devices&NORDIC),!!(q.devices&FTDI),!!(q.devices&FAILED));
    if(q.event==KIT_EVENT){
        const char *states[]={"idle","busy","ok","changed","missing","invalid-manifest","unavailable"};
        trace_event("kit.verify state=%s checked=%d errors=%d first_file=%.67s",
                    (unsigned)q.kit.state<7?states[q.kit.state]:"unknown",q.kit.checked,q.kit.errors,q.kit.path);
        kit=q.kit;
        kit.path[sizeof(kit.path)-1]=0;
        if(ui.page!=SETUP) strcpy(message,kit.state==KIT_GOOD?"Kit check passed":"See Kit for file issues");
    }
    int status;
    if(terminal_pid && waitpid(terminal_pid,&status,WNOHANG)==terminal_pid){
        flags|=PAINT;
        child_result("PuTTY",terminal_pid,status);
        terminal_pid=0;
    }
    if(!ui.simulation && ui.page==PREFLIGHT && (q.event==CUBE_EVENT || q.event==USB)){
        report=q.cube;
        const char *states[]={"idle","busy","none","single","multiple","error","unknown","timeout","stale"};
        const char *sources[]={"missing","installed","portable","custom","bad-path"};
        trace_event("dfu source=%s state=%s count=%d",
            (unsigned)report.source<5?sources[report.source]:"unknown",
            (unsigned)report.state<9?states[report.state]:"unknown",report.count);
        report.version[sizeof(report.version)-1]=0;
        report.index[sizeof(report.index)-1]=0;
        report.serial[sizeof(report.serial)-1]=0;
    }
    for(int j=0;j<4;j++) if(children[j] && waitpid(children[j],&status,WNOHANG)==children[j]) {
        flags|=PAINT;
        child_result(tools[j].name,children[j],status);
        children[j]=0;
    }
    if(q.event==PORT_EVENT){
        if(q.port.kind==PORT_DATA) support.received+=q.port.length;
        else {
            const char *states[]={"empty","ready","connected","error","lost","data","closed"};
            trace_event("serial.state %s os_error=%d ports=%d rx_bytes=%llu tx_requested=%llu",
                (unsigned)q.port.kind<7?states[q.port.kind]:"unknown",q.y,q.port.length,support.received,support.sent);
        }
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
    else if(q.event==BACK) dispatch(parent_action());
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
    if(q.event==ENTER && ui.page==REHEARSE && (practice.invalid || practice.overflow))
        trace_event("rehearsal.invalid_input overflow=%d",practice.overflow);
    if(previous!=ui.page) trace_event("page %s -> %s simulation=%d",page_name(previous),page_name(ui.page),ui.simulation);
    if(terminal_pid || children[0] || children[1]) flags|=WATCH_CHILD;
    if(flags&HIDE) trace_event("tray.hide");
    if(flags&SCAN_USB) trace_event("dfu.list start");
    if(flags&FIND_CUBE) trace_event("dfu.locate start");
    if(flags&PORT_COMMAND){
        if(outgoing.kind==PORT_WRITE) support.sent+=outgoing.length;
        else trace_event("serial.command %s",outgoing.kind==PORT_OPEN?"open":outgoing.kind==PORT_CLOSE?"close":
                         outgoing.kind==PORT_LIST?"list":"next");
    }
    if(flags&PAINT) draw();
    return flags;
}
static void clay_error(Clay_ErrorData d){
    trace_event("layout.error type=%d",d.errorType);
    fprintf(stderr,"Layout: %.*s\n",d.errorText.length,d.errorText.chars);
    exit(1);
}
#include "session.h"
