// Included by launcher.c. This adapter only reads fixed paths beneath the kit.
typedef struct { const char *path; size_t bytes; uint32_t crc; } KitFile;
typedef struct { int family; const char *label; } Variant;
#include "firmware_catalog.h"
enum { MULTI=3, NIMAGES=sizeof(variants)/sizeof(*variants), NPHOTOS=5 };
_Static_assert(sizeof(kit_files)/sizeof(*kit_files)==NIMAGES+NPHOTOS,"catalog size");
static const char *family_names[]={"enLink Zone","enLink IAQ","enLink OAQ"};
static int family,selection;
static bool photos[NPHOTOS];
bool load_photo(int index,const unsigned char *data,int bytes);
enum FileState { ABSENT, DAMAGED, MATCHED };
static enum FileState file_state;
static DfuReport report;

static void preflight_view(void){
    static char cli[90],identity[96];
    bool demo=ui.simulation;
    bool found=demo || (report.source>=CUBE_INSTALLED && report.source<=CUBE_CUSTOM);
    bool busy=report.state==DFU_BUSY;
    const char *location=demo?"Simulation only  /  No external program will run.":
        report.source==CUBE_CUSTOM?"Using the directory set in POLYGON_CUBE_BIN.":
        report.source==CUBE_INSTALLED?"Found in the local ST installation.":
        report.source==CUBE_PORTABLE?"Found in the portable kit.":
        report.source==CUBE_BAD_PATH?"Check the absolute bin path in POLYGON_CUBE_BIN.":
        "Install the ST tool or set POLYGON_CUBE_BIN to its bin folder.";
    snprintf(cli,sizeof(cli),"STM32CubeProgrammer%s%s",!found?"  /  CLI missing":
             report.version[0]?"  /  v":"",report.version);
    const char *title="USB scan", *detail="Scan lists DFU interfaces only. No device will be programmed.";
    switch(report.state){
        case DFU_BUSY: title="Scanning USB...";detail="Waiting for CubeProgrammer. The scan stops after 10 seconds.";break;
        case DFU_NONE: title="No DFU devices listed";detail="Check boot mode, data cable, USB driver and permissions.";break;
        case DFU_MULTIPLE: title="Multiple DFU devices";detail="Isolate the intended device and repeat the scan.";break;
        case DFU_SINGLE:
            title=demo?"Simulated DFU device":"One DFU device listed";
            snprintf(identity,sizeof(identity),"%s  /  Serial  %s",report.index,report.serial);
            detail=identity;
            break;
        case DFU_STALE: title="Scan expired";detail="Scan again after a USB change or after 30 seconds.";break;
        case DFU_TIMEOUT: title="Scan timed out";detail="Close competing tools and retry.";break;
        case DFU_ERROR: title="Scan failed";detail="Check the CLI installation, USB driver and permissions.";break;
        case DFU_UNKNOWN: title="Unrecognized response";detail="The CLI did not return a complete, recognizable DFU list.";break;
        default: if(!found) detail="Locate CubeProgrammer to enable USB scanning.";
    }
    CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(29)},.childAlignment=MIDDLE}}){
        label(variants[selection].label,19,true,brand);
        spacer();
        label(demo?"Simulation  /  No hardware access":"Read only  /  Programming disabled",17,true,orange);
    }
    row(cli,location,!busy && !demo?FIND_AGAIN:0,"Find again");
    row("USB discovery",demo?"Example STM32 device":ui.device&DFU?"STM32 bootloader ID 0483:DF11 present. The model is unknown.":
        ui.device&FAILED?"System USB inventory unavailable. The CLI can still scan.":
        "No 0483:DF11 bootloader detected. Check the device and cable.",0,NULL);
    row(title,detail,found && !busy?LIST_DFU:0,demo?"Try scan":"Scan USB");
    if(demo){
        CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(70)},.childAlignment=MIDDLE,.childGap=10}}){
            label("Simulate",17,true,sub);
            button(DEMO_NONE,"No device",120,SECONDARY);
            button(DEMO_MANY,"Two devices",132,SECONDARY);
            button(DEMO_EXPIRE,"Expired",110,SECONDARY);
            button(DEMO_FAILED,"Scan error",120,SECONDARY);
        }
    }else row("Confirm identity","Compare the serial with the intended unit. USB identity alone cannot confirm sensor options.",0,NULL);
}
static void serial_view(void){
    bool present=terminal_present();
    label(variants[selection].label,19,true,brand);
    row(present?"PuTTY configuration":"PuTTY unavailable",
        ui.simulation?"Simulation keeps all terminal sessions closed.":present?terminal_path():
        IsWindows()?"Restore tools/windows/putty/putty.exe from the bench kit.":"Install the Ubuntu putty package or use your preferred serial terminal.",
        present && !ui.simulation?OPEN_TERMINAL:0,"Open PuTTY");
    row("Integrated terminal","Start in demo mode. Select a normal serial port only after leaving DFU.",CONSOLE,"Terminal");
    row("Line settings","115200 baud   /   8 data bits   /   1 stop bit   /   No parity",0,NULL);
    row("Verify service","Check join settings, ADR and 15-minute reports in ExactAire. Keep terminal logging off.",0,NULL);
}

// CRC32 is a quick copy check. The importer pins the entire source ZIP by SHA-256.
static enum FileState inspect_bytes(int i,unsigned char **matched){
    const KitFile *file=&kit_files[i];
    FILE *f=fopen(file->path,"rb");
    if(!f) return ABSENT;
    unsigned char *data=malloc(file->bytes);
    bool ok=data && fread(data,1,file->bytes,f)==file->bytes && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if(ok){
        static uint32_t table[256];
        if(!table[1]) for(int j=0;j<256;j++){
            uint32_t v=j;
            for(int k=0;k<8;k++) v=(v>>1)^((v&1)?0xedb88320u:0);
            table[j]=v;
        }
        uint32_t crc=0xffffffffu;
        for(size_t j=0;j<file->bytes;j++) crc=(crc>>8)^table[(crc^data[j])&255];
        ok=~crc==file->crc;
        if(ok && i>=NIMAGES) ok=load_photo(5+i-NIMAGES,data,file->bytes);
    }
    if(matched && ok) *matched=data;
    else free(data);
    return ok?MATCHED:DAMAGED;
}
static enum FileState inspect_file(int i){return inspect_bytes(i,NULL);}
static bool firmware_action(int id){
    if(id==TOOL+2){
        for(int i=0;i<NPHOTOS;i++) if(!photos[i]) photos[i]=inspect_file(NIMAGES+i)==MATCHED;
        ui.page=FAMILIES;
    }else if(id>=FAMILY && id<FAMILY+MULTI && (ui.page==FAMILIES || ui.page==REVIEW)){
        family=id-FAMILY;
        ui.page=VARIANTS;
    }else{
        if(id==TOOL+3){
            family=MULTI;
            selection=NIMAGES-1;
        }else if(id>=MATCH && id<MATCH+NIMAGES && ui.page==VARIANTS && variants[id-MATCH].family==family){
            selection=id-MATCH;
        }else if(id!=RECHECK || (ui.page!=REVIEW && ui.page!=PREFLIGHT && ui.page!=SERIAL_SETUP && ui.page!=REHEARSE)) return false;
        file_state=inspect_file(selection);
        ui.page=REVIEW;
    }
    return true;
}
static void photo(int i,int w,int h){
    CLAY_AUTO_ID({.layout={.sizing={FIX(w),FIX(h)},.childAlignment=CENTER}}){
        if(photos[i]) image(5+i,w,h);
        else label("Photo unavailable",16,false,sub);
    }
}
static void family_view(void){
    const char *aliases[]={"IAQ","IAQ+","OAQ"};
    const char *models[]={"ENL-ZN-LVC or LVCM","ENL-IAQ-C","ENL-OAQ or OAQ-C"};
    label("Match the enclosure, then check the printed model and fitted sensors.",19,false,sub);
    CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childGap=16}}){
        for(int i=0;i<MULTI;i++){
            PANEL(GROW,GROW){
                CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childAlignment=CENTER,.childGap=7,DOWN},
                              .backgroundColor=paper,.cornerRadius=CLAY_CORNER_RADIUS(12)}){
                    label(aliases[i],16,true,brand);
                    label(family_names[i],24,true,ink);
                    int side=smaller(292,smaller((view.layout.w-190)/3,(view.layout.h-468)*.84f));
                    photo(i,side,side);
                    label(models[i],17,false,sub);
                    gap(3);
                    button(FAMILY+i,"Choose model",164,PRIMARY);
                }
            }
        }
    }
    label("7.17  /  915H only     Check other models or extra sensor options with engineering.",16,true,sub);
}
static void variant_view(void){
    label(family==0?"Both Zone models use GSS. Check for the final M on the label.":
          family==1?"Check the CO2 module and confirm a Sensirion particulate sensor is fitted.":
          "Check the label for Basic or OAQ-C. For OAQ-C, identify the CO2 module.",19,false,sub);
    int pw=smaller(550,(view.layout.w-140)*.46f);
    int ph=smaller(pw*.53f,(view.layout.h-392)*.44f);
    CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childGap=16}}){
        PANEL(GROW,GROW){
            CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childAlignment=CENTER,.childGap=12,DOWN},
                          .backgroundColor=paper,.cornerRadius=CLAY_CORNER_RADIUS(12)}){
                label("Model and sensor",22,true,ink);
                for(int i=0;i<NIMAGES;i++) if(variants[i].family==family)
                    button(MATCH+i,variants[i].label,smaller(366,view.layout.w*.37f),SECONDARY);
                gap(4);
                label("No exact match? Stop here.",17,true,orange);
                label("A shared USB ID cannot identify a model.",16,false,sub);
            }
        }
        PANEL(FIX(pw+40),GROW){
            CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childAlignment=CENTER,.childGap=5,DOWN},
                          .backgroundColor=paper,.cornerRadius=CLAY_CORNER_RADIUS(12)}){
                for(int i=3;i<(family==0?4:5);i++){
                    label(i==3?"GSS":"Sunrise",17,true,brand);
                    photo(i,pw,family==0?pw*.53f:ph);
                }
            }
        }
    }
    label("Review only  /  No device connection or programming",16,true,sub);
}
static void review_view(void){
    bool ms=family==MULTI;
    const char *check=file_state==MATCHED?"Size and CRC match":file_state==ABSENT?
        "Missing or unreadable file":"File mismatch  /  Do not use";
    CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(29)},.childAlignment=MIDDLE}}){
        label(ms?"0.16.6  /  US  /  ARM ELF":"7.17  /  915H  /  Intel HEX",19,true,brand);
        spacer();
        label("Candidate only  /  Programming disabled",17,true,orange);
    }
    row(check,kit_files[selection].path,RECHECK,"Check again");
    if(ms){
        row("Source archive","The standalone ELF and the nested US release ZIP contained the same firmware.",0,NULL);
        row("Commissioning requires review","The archived ST-LINK workflow also writes device identity and keys to EEPROM.",0,NULL);
        row("Practice a job","Try a barcode, choose a job type and rehearse success or failure.",REHEARSE,"Rehearse");
    }else{
        row("Before service","Confirm the exact sensor options and region. Securely preserve the device join settings.",0,NULL);
        row("Service tools","STM32CubeProgrammer over USB DFU and PuTTY at 115200 baud, 8N1.",PREFLIGHT,"Check DFU");
        row("After service","Check join settings, ADR on and 15-minute reporting in ExactAire.",SERIAL_SETUP,"Serial setup");
    }
}
