// Included by launcher.c. A single synchronous request owns at most one frame.
static bool transfer(int fd,void *p,size_t bytes,bool sending){
    char *s=p;
    while(bytes){
        ssize_t n=sending?write(fd,s,bytes):read(fd,s,bytes);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return false;
        bytes-=n; s+=n;
    }
    return true;
}
static int desktop(bool smoke){
    trace_event("desktop.start");
    int input[2],output[2],pid;
    if(pipe2(input,O_CLOEXEC)||pipe2(output,O_CLOEXEC)){trace_event("desktop.pipe_error errno=%d",errno);perror("pipe");return 1;}
    char *exe=IsWindows()?"runtime/windows/desktop.exe":"runtime/linux/desktop";
    posix_spawn_file_actions_t a;
    int rc=posix_spawn_file_actions_init(&a);
    if(!rc) rc=posix_spawn_file_actions_adddup2(&a,input[0],0);
    if(!rc) rc=posix_spawn_file_actions_adddup2(&a,output[1],1);
    if(!rc) rc=posix_spawn(&pid,exe,&a,NULL,(char *[]){exe,smoke?"--smoke":NULL,NULL},environ);
    if(rc){trace_event("desktop.spawn_error errno=%d",rc);fprintf(stderr,"Cannot start %s: %s\n",exe,strerror(rc));return 1;}
    posix_spawn_file_actions_destroy(&a);
    close(input[0]);close(output[1]);
    Request q;
    int frames=0;
    bool stopped=false;
    while(transfer(output[0],&q,sizeof(q),false)){
        if(q.event==STOP){
            const char *stages[]={"normal","video","window","renderer","initial-frame","event-loop"};
            if(q.x) trace_event("desktop.error stage=%s os_error=%d",(unsigned)q.x<6?stages[q.x]:"unknown",q.y);
            stopped=true;
            break;
        }
        if(q.event<START || q.event>CHILD_POLL || (q.devices&~(USB_FAMILIES|FAILED))) break;
        if(q.event==START || q.event==RESIZE){
            if(q.view.pixels.w<1 || q.view.pixels.w>MAX_W || q.view.pixels.h<1 || q.view.pixels.h>MAX_H ||
               q.view.layout.w<840 || q.view.layout.w>32000 || q.view.layout.h<670 || q.view.layout.h>32000) break;
            view=q.view;
            ui.focus=0;
        }
        Reply r={(uint32_t)update(q)};
        if(!transfer(input[1],&r,sizeof(r),true)) break;
        if(r.flags&PAINT){
            if(!transfer(input[1],frame,frame_bytes(view.pixels),true)) break;
            frames++;
        }
        if(r.flags&PORT_COMMAND){
            if(!transfer(input[1],&outgoing,sizeof(outgoing),true)) break;
            memset(&outgoing,0,sizeof(outgoing));
        }
    }
    close(input[1]);close(output[0]);
    int status=-1;
    int child=waitpid(pid,&status,0);
    trace_event("desktop.exit child=%d status=%#x frames=%d stopped=%d",child,status,frames,stopped);
    if(child!=pid || status || !stopped || !frames ||
       (smoke && (frames<8 || ui.simulation || ui.page!=LIBRARY))) {
        fprintf(stderr,"Desktop session failed after %d frames\n",frames);
        return 1;
    }
    if(smoke) printf("%s: %d SDL frames, BlueEye %s, Modbus %s\n",
        IsWindows()?"Windows":"Linux",frames,available(0)?"yes":"no",available(1)?"yes":"no");
    return 0;
}
#define CHECK(x) do { if(!(x)){fprintf(stderr,"Check failed at %d: %s\n",__LINE__,#x);return 1;} } while(0)
static int check_layout(void){
    draw();
    Clay_BoundingBox root=Clay_GetElementData(CLAY_ID("window")).boundingBox;
    CHECK(root.width==view.layout.w && root.height==view.layout.h);
    for(int j=0;j<ui.count;j++){
        int id=ui.controls[j];
        for(int k=0;k<j;k++) CHECK(id!=ui.controls[k]);
        Clay_BoundingBox b=Clay_GetElementData(CLAY_IDI("action",id)).boundingBox;
        CHECK(b.width>0 && b.height>0 && b.x>=0 && b.y>=0 && b.x+b.width<=root.width && b.y+b.height<=root.height);
        CHECK(hit(b.x+4,b.y+4)==id && hit(b.x+b.width-4,b.y+b.height-4)==id);
    }
    for(int row=0;row<view.pixels.h;row+=31){
        size_t left=(size_t)row*view.pixels.w*4,right=left+4*(view.pixels.w-1);
        CHECK(frame[left]>220 && frame[right]>220);
    }
    return 0;
}
static int click_control(int id){
    Clay_BoundingBox b=Clay_GetElementData(CLAY_IDI("action",id)).boundingBox;
    int x=b.x+b.width/2,y=b.y+b.height/2;
    CHECK(hit(x,y)==id);
    update((Request){.event=CLICK,.x=x,.y=y,.tray=ui.tray,.devices=ui.device});
    return 0;
}
static void typed(const char *text){
    Request r={.event=TEXT_EVENT,.tray=ui.tray,.devices=ui.device};
    r.port.length=snprintf(r.port.data,sizeof(r.port.data),"%s",text);
    update(r);
}
static int lab_tests(void){
    dispatch(LIBRARY);dispatch(CONSOLE);
    CHECK(ui.page==CONSOLE && terminal_origin==LIBRARY && console.demo);
    update((Request){.event=BACK});CHECK(ui.page==LIBRARY);
    dispatch(TOOL+2); dispatch(FAMILY+1); dispatch(MATCH+3);
    dispatch(SERIAL_SETUP);dispatch(CONSOLE);
    CHECK(ui.page==CONSOLE && console.demo && !dispatch(LIST_PORTS));
    typed("status"); CHECK(update((Request){.event=ENTER})&TEXT_MODE);
    CHECK(!console.input[0] && strstr(console.lines[console.used-2],"ADR on"));
    dispatch(CLEAR_OUTPUT); terminal_print("abc\r"); terminal_print("\ndef");
    CHECK(console.used==2 && !strcmp(console.lines[1],"def"));
    for(int i=0;i<150;i++) terminal_print("next\n");
    CHECK(console.used==HISTORY);
    dispatch(OLDER_OUTPUT); CHECK(console.offset==5);
    dispatch(NEWER_OUTPUT); CHECK(!console.offset);
    ui.testing=false;
    ui.simulation=true;
    CHECK(!dispatch(LIST_PORTS) && console.demo);
    ui.simulation=false;
    CHECK(dispatch(LIST_PORTS)==PORT_COMMAND && outgoing.kind==PORT_LIST);
    port_response((PortMessage){.kind=PORT_READY,.data="VIRTUAL",.length=1});
    CHECK(dispatch(CONNECT_PORT)==PORT_COMMAND && outgoing.kind==PORT_OPEN && !strcmp(outgoing.data,"VIRTUAL"));
    port_response((PortMessage){.kind=PORT_LIVE,.data="VIRTUAL",.length=1});
    typed("test");dispatch(ENDING);dispatch(ENDING);
    CHECK(dispatch(SEND_LINE)==PORT_COMMAND && outgoing.length==6 && !memcmp(outgoing.data,"test\r\n",6));
    port_response((PortMessage){.kind=PORT_LIVE});
    typed("abcdefghijklmnopqrstuvwxyz0123456789abcdefg");
    CHECK(console.rejected && !dispatch(SEND_LINE));
    CHECK(update((Request){.event=BACK})&PORT_COMMAND);
    CHECK(outgoing.kind==PORT_CLOSE && ui.page==SERIAL_SETUP && !console.used);
    ui.testing=true;
    dispatch(TOOL+3); dispatch(REHEARSE);
    CHECK(ui.page==REHEARSE && practice.step==SCAN_LABEL);
    typed("FF--44");dispatch(VALIDATE_CODE);
    CHECK(practice.invalid && practice.step==SCAN_LABEL);
    dispatch(CLEAR_CODE);typed("aabbccddeeff00112");dispatch(VALIDATE_CODE);
    CHECK(practice.invalid && practice.overflow);
    dispatch(CLEAR_CODE);typed("aabbccddeeff0011");
    update((Request){.event=ENTER});update((Request){.event=ENTER});
    CHECK(practice.step==CHOOSE_JOB && !strcmp(practice.suffix,"FF0011"));
    dispatch(NEW_ID); CHECK(practice.provision && practice.step==CHECK_PLAN);
    if(file_state==MATCHED){
        int actual=selection;
        selection=0; dispatch(RUN_DEMO); CHECK(practice.step==CHECK_PLAN);
        selection=actual;
        for(int i=RUN_DEMO;i<=DROP_DEMO;i++){
            CHECK(!dispatch(i) && practice.step==RESULT && practice.outcome==i);
            CHECK(practice.result[0] && inspect_file(selection)==MATCHED);
            dispatch(PREVIOUS_STEP);
        }
    }else {dispatch(RUN_DEMO);CHECK(practice.step==CHECK_PLAN);}
    dispatch(PREVIOUS_STEP);dispatch(KEEP_ID);
    CHECK(!practice.provision && practice.step==CHECK_PLAN);
    update((Request){.event=HOME});
    CHECK(!practice.code[0] && !practice.suffix[0]);
    return 0;
}
static int tests(void){
    CHECK(classify(0x0483,0x5740)==STM);
    CHECK(classify(0x0483,0xdf11)==DFU && !classify(0x0484,0xdf11));
    CHECK(classify(0x1915,0x521f)==NORDIC && classify(0x1915,0xc00a)==NORDIC);
    CHECK(classify(0x0403,0x6001)==FTDI && classify(0x1915,1)==0);
    CHECK(!available(2)&&!available(3));
    CHECK(update((Request){.event=START,.tray=1})==PAINT);
    CHECK(ui.page==LIBRARY && ui.count==8+IsWindows()+available(1));
    CHECK(check_layout()==0);
    CHECK(update((Request){.event=USB,.devices=STM})&ALERT);
    CHECK(ui.page==DEVICES && !children[0] && !children[1]);
    CHECK(!(update((Request){.event=USB,.devices=STM})&ALERT));
    update((Request){.event=USB});
    CHECK(!mask());
    CHECK(!click_control(SIMULATE));
    CHECK(ui.simulation && ui.page==DEVICES);
    CHECK(!check_layout() && !click_control(TOOL+1));
    CHECK(ui.page==DETAILS && ui.selected==1 && !children[1]);
    CHECK(!check_layout() && !click_control(GO_BACK) && ui.page==DEVICES);
    CHECK(!click_control(TOOL+2) && !click_control(FAMILY));
    CHECK(!click_control(GO_BACK) && ui.page==FAMILIES);
    update((Request){.event=BACK}); CHECK(ui.page==DEVICES);
    CHECK(!click_control(SIMULATE) && !ui.simulation);
    CHECK(!click_control(SETUP) && !click_control(SUPPORT) && ui.page==SUPPORT);
    CHECK(!check_layout() && !click_control(GO_BACK) && ui.page==SETUP);
    CHECK(!click_control(TOOL+1) && ui.page==DETAILS);
    CHECK(!click_control(GO_BACK) && ui.page==SETUP);
    CHECK(!click_control(CONSOLE) && console.demo);
    CHECK(!click_control(LIBRARY) && !console.demo);
    CHECK(dispatch(MINIMIZE)==HIDE);
    CHECK(update((Request){.event=USB,.devices=DFU})&ALERT);
    CHECK(ui.page==DEVICES && !dispatch(LIST_DFU));
    dispatch(SIMULATE);
    dispatch(TOOL+2);dispatch(FAMILY);dispatch(MATCH);
    CHECK(!dispatch(PREFLIGHT) && ui.page==PREFLIGHT);
    CHECK(!dispatch(LIST_DFU) && report.state==DFU_SINGLE);
    dispatch(DEMO_NONE); CHECK(report.state==DFU_NONE);
    dispatch(DEMO_MANY); CHECK(report.state==DFU_MULTIPLE);
    dispatch(DEMO_EXPIRE); CHECK(report.state==DFU_STALE);
    dispatch(DEMO_FAILED); CHECK(report.state==DFU_ERROR);
    dispatch(RECHECK); dispatch(SERIAL_SETUP); dispatch(OPEN_TERMINAL);
    CHECK(ui.page==SERIAL_SETUP && !terminal_pid);
    dispatch(SIMULATE);
    dispatch(TOOL+2);dispatch(FAMILY);dispatch(MATCH);
    // Exercise the real core/host protocol without sending these flags to a host.
    ui.testing=false;
    dispatch(SETUP);
    CHECK(dispatch(VERIFY_KIT)==CHECK_KIT && !dispatch(VERIFY_KIT));
    update((Request){.event=KIT_EVENT,.kit={.state=KIT_GOOD,.checked=22}});
    CHECK(kit.state==KIT_GOOD && kit.checked==22);
    dispatch(TOOL+2);dispatch(FAMILY);dispatch(MATCH);
    CHECK(dispatch(PREFLIGHT)==FIND_CUBE);
    CHECK(!dispatch(LIST_DFU));
    update((Request){.event=CUBE_EVENT,.cube={.source=CUBE_INSTALLED}});
    CHECK(dispatch(LIST_DFU)==SCAN_USB && !dispatch(LIST_DFU));
    update((Request){.event=USB,.devices=DFU,.cube={.source=CUBE_INSTALLED,.state=DFU_STALE}});
    CHECK(ui.page==PREFLIGHT && report.state==DFU_STALE);
    update((Request){.event=BACK});
    CHECK(ui.page==REVIEW && selection==0);
    ui.testing=true;
    update((Request){.event=USB});
    dispatch(TOOL+2);
    CHECK(ui.page==FAMILIES);
    for(int i=0;i<NIMAGES-1;i++){
        dispatch(FAMILY+variants[i].family);
        CHECK(ui.page==VARIANTS);
        dispatch(MATCH+NIMAGES-1);
        CHECK(ui.page==VARIANTS);
        dispatch(MATCH+i);
        CHECK(ui.page==REVIEW && selection==i);
        if(!access("firmware/review.json",R_OK)) CHECK(file_state==MATCHED);
        CHECK(update((Request){.event=USB,.devices=STM})&ALERT);
        CHECK(ui.page==REVIEW && selection==i);
        update((Request){.event=USB});
        dispatch(TOOL+2);
    }
    dispatch(TOOL+3);
    CHECK(!dispatch(PREFLIGHT) && ui.page==REVIEW);
    CHECK(ui.page==REVIEW && variants[selection].family==MULTI && !children[2] && !children[3]);
    if(!access("firmware/review.json",R_OK)){
        CHECK(file_state==MATCHED);
        for(int i=0;i<NPHOTOS;i++) CHECK(photos[i]);
    }
    CHECK(!lab_tests());
    const Size sizes[]={{1366,768},{1920,1080},{1920,1200},{3840,2160},{3440,1440},
                        {1280,720},{1024,768},{900,1000},{844,1100},{1080,1920},{640,420}};
    for(size_t k=0;k<sizeof(sizes)/sizeof(*sizes);k++){
        Size s=sizes[k],start=initial_size(s.w,s.h);
        CHECK(start.w<s.w && start.h<s.h);
        view=viewport(s.w,s.h,k%2?1.5f:1.f);
        CHECK(frame_bytes(view.pixels)<=sizeof(frame));
        CHECK(abs(view.layout.w*s.h-view.layout.h*s.w)<=s.w+s.h);
        ui.tray=true;
        ui.device=USB_FAMILIES;
        for(int page=LIBRARY;page<=SETUP;page++){
            ui.page=page;
            CHECK(!check_layout());
        }
        dispatch(SUPPORT); CHECK(!check_layout()); dispatch(GO_BACK);
        kit=(KitReport){.state=KIT_CHANGED,.errors=1,.path="tools/windows/blueeye/tools/connectivity_4.1.4_usb_with_s140.zip"};
        CHECK(!check_layout());
        dispatch(TOOL+2); CHECK(!check_layout());
        dispatch(FAMILY+2); CHECK(!check_layout());
        dispatch(MATCH+6); CHECK(!check_layout());
        dispatch(FAMILY+1); CHECK(!check_layout());
        dispatch(MATCH+3); CHECK(!check_layout());
        dispatch(SERIAL_SETUP); CHECK(!check_layout());
        dispatch(CONSOLE); CHECK(!check_layout());
        update((Request){.event=BACK});
        update((Request){.event=BACK}); CHECK(ui.page==REVIEW);
        dispatch(PREFLIGHT); CHECK(!check_layout());
        report=(DfuReport){.source=CUBE_CUSTOM,.state=DFU_SINGLE,.index="USB1",.serial="012345678901234567890123"};
        CHECK(!check_layout());
        update((Request){.event=BACK});
        update((Request){.event=BACK});
        CHECK(ui.page==VARIANTS && family==1);
        dispatch(TOOL+3); CHECK(!check_layout());
        dispatch(REHEARSE);CHECK(!check_layout());
        dispatch(SAMPLE_CODE);dispatch(VALIDATE_CODE);CHECK(!check_layout());
        dispatch(KEEP_ID);CHECK(!check_layout());
        dispatch(FAIL_DEMO);CHECK(!check_layout());
    }
    int pid,code;
    int err=start_tool(IsWindows()?"runtime/windows/desktop.exe":"runtime/linux/desktop",&pid,"--probe");
    if(err) fprintf(stderr,"Child probe failed: %d %s\n",err,strerror(err));
    CHECK(err==0);
    CHECK(waitpid(pid,&code,0)==pid && code==0);
    printf("Passed layout, navigation, USB rules, simulation, firmware, terminal, rehearsal and tool guards\n");
    return 0;
}
int main(int argc,char **argv){
    char root[PATH_MAX];
    if(!IsLinux() && !IsWindows()) return 2;
    // Explorer may launch us without standard handles. Reserve 0..2
    // before making pipes or inheriting handles in posix_spawn.
    for(int i=0;i<3;i++){
        if(fcntl(i,F_GETFD)!=-1) continue;
        int fd=open("/dev/null",O_RDWR);
        if(fd<0 || (fd!=i && dup2(fd,i)<0)) return 1;
        if(fd!=i) close(fd);
    }
    if(!realpath(GetProgramExecutableName(),root)){perror("locate kit");return 1;}
    char *sep=strrchr(root,'/');
    if(!sep){fprintf(stderr,"Invalid executable location: %s\n",root);return 1;}
    *sep=0;
    if(chdir(root)){perror(root);return 1;}
    if(argc==1 || (argc==2 && (!strcmp(argv[1],"--smoke") || !strcmp(argv[1],"--support") ||
                               !strcmp(argv[1],"--support-modbus")))){
        diagnostics_init(argc==1?"desktop":argv[1]);
        if(argc==2 && strcmp(argv[1],"--smoke")){
            bool ok=save_report(!strcmp(argv[1],"--support-modbus"));
            puts(support.result);
            return ok?0:1;
        }
    }
    if(argc==2 && !strcmp(argv[1],"--verify")){
        const char *host=IsWindows()?"runtime/windows/desktop.exe":"runtime/linux/desktop";
        int pid,code;
        if(posix_spawn(&pid,host,NULL,NULL,(char *[]){(char *)host,"--verify",NULL},environ) ||
           waitpid(pid,&code,0)!=pid || code) return 1;
        return 0;
    }
    signal(SIGPIPE,SIG_IGN);
    uint32_t size=Clay_MinMemorySize();
    void *arena=calloc(1,size);
    if(!arena) return 1;
    Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(size,arena),(Clay_Dimensions){view.layout.w,view.layout.h},
                    (Clay_ErrorHandler){.errorHandlerFunction=clay_error});
    trace_event("renderer.loading");
    paint_init();
    trace_event("renderer.ready");
    if(argc==1) return desktop(false);
    ui.testing=true;
    if(!strcmp(argv[1],"--smoke")) return desktop(true);
    if(!strcmp(argv[1],"--test")) return tests();
    if(!strcmp(argv[1],"--snapshot")){
        ui.tray=true;
        if(argc>3){
            int w,h;
            if(sscanf(argv[3],"%dx%d",&w,&h)!=2 || w<640 || w>7680 || h<420 || h>4320) return 2;
            view=viewport(w,h,1);
        }
        if(argc>2 && !strcmp(argv[2],"devices")) dispatch(SIMULATE);
        if(argc>2 && !strcmp(argv[2],"package")) dispatch(SETUP);
        if(argc>2 && !strcmp(argv[2],"diagnostics")) {dispatch(SETUP);dispatch(SUPPORT);}
        if(argc>2 && !strcmp(argv[2],"synetica")) dispatch(TOOL+2);
        if(argc>2 && !strcmp(argv[2],"models")) {dispatch(TOOL+2);dispatch(FAMILY+2);}
        if(argc>2 && !strcmp(argv[2],"review")) {dispatch(TOOL+2);dispatch(FAMILY+2);dispatch(MATCH+6);}
        if(argc>2 && !strcmp(argv[2],"serial")) {dispatch(TOOL+2);dispatch(FAMILY+1);dispatch(MATCH+3);dispatch(SERIAL_SETUP);}
        if(argc>2 && !strcmp(argv[2],"multisensor")) dispatch(TOOL+3);
        if(argc>2 && !strcmp(argv[2],"terminal")){
            dispatch(CONSOLE);
            typed("status");dispatch(SEND_LINE);typed("version");dispatch(SEND_LINE);
        }
        if(argc>2 && (!strcmp(argv[2],"barcode") || !strcmp(argv[2],"job") || !strcmp(argv[2],"result"))){
            dispatch(TOOL+3);dispatch(REHEARSE);dispatch(SAMPLE_CODE);
            if(strcmp(argv[2],"barcode")){dispatch(VALIDATE_CODE);dispatch(KEEP_ID);}
            if(!strcmp(argv[2],"result")) dispatch(FAIL_DEMO);
        }
        if(argc>2 && (!strcmp(argv[2],"dfu") || !strcmp(argv[2],"dfu-demo"))){
            ui.simulation=!strcmp(argv[2],"dfu-demo");
            dispatch(TOOL+2);dispatch(FAMILY+1);dispatch(MATCH+3);dispatch(PREFLIGHT);
            if(ui.simulation) dispatch(LIST_DFU);
        }
        draw();
        return !snapshot("preview.png");
    }
    fprintf(stderr,"Options: --test, --smoke, --support, --support-modbus, --verify, --snapshot [library|devices|package|diagnostics|synetica|models|review|multisensor|dfu|dfu-demo|serial|terminal|barcode|job|result] [WxH]\n");
    return 2;
}
