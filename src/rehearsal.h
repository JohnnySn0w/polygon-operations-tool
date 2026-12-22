// Rehearsal only. The archived provisioning script and any production credentials stay external.
enum { SCAN_LABEL, CHOOSE_JOB, CHECK_PLAN, RESULT };
static struct {
    int step,outcome;
    char code[17],suffix[7];
    char result[110];
    bool overflow,invalid,provision;
} practice;
static void reset_practice(void){memset(&practice,0,sizeof(practice));}
static void rehearse_copy(int fault){
    // The ELF is opaque data. No board memory map or EEPROM is assumed.
    if(family!=MULTI || variants[selection].family!=MULTI) return;
    bool ready=file_state==MATCHED;
    unsigned char *source=NULL;
    file_state=inspect_bytes(selection,&source);
    if(!ready || !source){free(source);return;}
    size_t bytes=kit_files[selection].bytes;
    unsigned char *scratch=malloc(bytes);
    if(!scratch){free(source);strcpy(message,"Not enough memory for rehearsal");return;}
    size_t sent=fault==DROP_DEMO?bytes/2:bytes;
    memcpy(scratch,source,sent);
    if(fault==FAIL_DEMO) scratch[bytes/2]^=1;
    practice.outcome=sent!=bytes?DROP_DEMO:memcmp(scratch,source,bytes)?FAIL_DEMO:RUN_DEMO;
    snprintf(practice.result,sizeof(practice.result),"%zu of %zu bytes copied in memory. %s",sent,bytes,
        practice.outcome==RUN_DEMO?"All bytes matched.":practice.outcome==DROP_DEMO?
        "Transfer interrupted.":"Copy differs from the source.");
    free(scratch);free(source);
    trace_event("rehearsal.result provision=%d outcome=%d simulated_bytes=%zu",practice.provision,practice.outcome,sent);
    practice.step=RESULT;
}
static void type_code(char c){
    size_t n=strlen(practice.code);
    if(c>='a' && c<='f') c-=32;
    if(n>=16 || c<32 || c>126) practice.overflow=true;
    else practice.code[n]=c;
    practice.invalid=false;
}
static void practice_action(int id){
    if(id==REHEARSE && (ui.page==REHEARSE || (ui.page==REVIEW && family==MULTI))){
        reset_practice();ui.page=REHEARSE;
    }else if(ui.page==REHEARSE){
        if(id==PREVIOUS_STEP){
            if(practice.step==RESULT){
                practice.step=CHECK_PLAN;
                file_state=inspect_file(selection);
            }
            else if(practice.step>SCAN_LABEL) practice.step--;
            else ui.page=REVIEW;
        }else if(practice.step==SCAN_LABEL){
            if(id==CLEAR_CODE || id==SAMPLE_CODE){
                reset_practice();
                if(id==SAMPLE_CODE) strcpy(practice.code,"A1B2C3");
            }else if(id==VALIDATE_CODE){
                size_t n=strlen(practice.code);
                practice.invalid=practice.overflow || (n!=6 && n!=16) ||
                    strspn(practice.code,"0123456789ABCDEF")!=n;
                if(!practice.invalid){
                    strcpy(practice.suffix,practice.code+n-6);
                    practice.step=CHOOSE_JOB;
                }
            }
        }else if(practice.step==CHOOSE_JOB && (id==KEEP_ID || id==NEW_ID)){
            practice.provision=id==NEW_ID;
            file_state=inspect_file(selection);
            practice.step=CHECK_PLAN;
        }else if(practice.step==CHECK_PLAN && (id==RUN_DEMO || id==FAIL_DEMO || id==DROP_DEMO)){
            rehearse_copy(id);
        }
    }
}
static void practice_view(void){
    const char *steps[]={"01   Barcode","02   Job type","03   Review","04   Result"};
    CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(44)},.childAlignment=MIDDLE,.childGap=10}}){
        for(int i=0;i<4;i++){
            bool here=practice.step==i;
            CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.childAlignment=CENTER},
                          .backgroundColor=here?tint:canvas,.cornerRadius=CLAY_CORNER_RADIUS(9)}){
                label(steps[i],17,here,here?brand:sub);
            }
        }
    }
    if(practice.step==SCAN_LABEL){
        row("Scan or type a practice label","Use six hex digits or a 16-digit DevEUI. Only the final six digits are used.",SAMPLE_CODE,"Use sample");
        PANEL(GROW,FIX(95)){
            CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.padding={22,18,0,0},.childAlignment=MIDDLE,.childGap=12},
                          .backgroundColor=paper,.cornerRadius=CLAY_CORNER_RADIUS(12)}){
                label(practice.code[0]?practice.code:"Waiting for keyboard or scanner...",23,true,practice.code[0]?ink:sub);
                spacer();
                if(practice.code[0] || practice.overflow) button(CLEAR_CODE,"Clear",94,SECONDARY);
                button(VALIDATE_CODE,"Continue",130,PRIMARY);
            }
        }
        if(practice.overflow) label("Input too long or unsupported. Clear the field and scan again.",17,true,orange);
        else if(practice.invalid) label("Enter exactly 6 or 16 characters using 0-9 and A-F.",17,true,orange);
    }else{
        CLAY_AUTO_ID({.layout={.childGap=12,.childAlignment=MIDDLE}}){
            label("Label suffix",17,false,sub);
            label(practice.suffix,20,true,ink);
        }
        if(practice.step==CHOOSE_JOB){
            row("Upgrade an existing unit","Keep its current identity. Simulate the firmware check only.",KEEP_ID,"Upgrade");
            row("Commission a new unit","Rehearse an identity check with a placeholder. No keys are generated.",NEW_ID,"New unit");
        }else if(practice.step==CHECK_PLAN){
            row(file_state==MATCHED?"US 0.16.6  /  Image matched":"Image missing or changed  /  Restore the kit",kit_files[selection].path,0,NULL);
            row(practice.provision?"New unit":"Upgrade",practice.provision?
                "Use a placeholder identity. No keys are generated.":"Keep the existing device identity.",0,NULL);
            CLAY_AUTO_ID({.layout={.childGap=12}}){
                button(RUN_DEMO,file_state==MATCHED?"Run rehearsal":"Recheck",170,PRIMARY);
                if(file_state==MATCHED){
                    button(FAIL_DEMO,"Simulate mismatch",180,PLAIN);
                    button(DROP_DEMO,"Simulate probe loss",180,PLAIN);
                }
            }
        }else{
            bool ok=practice.outcome==RUN_DEMO;
            row(ok?"Rehearsal passed":practice.outcome==FAIL_DEMO?"Simulated verify failure":"Simulated probe loss",
                practice.result,0,NULL);
            row(practice.provision?"New unit  /  Placeholder only":"Upgrade  /  No identity change",
                ok?"No firmware, EEPROM, keys or device settings were written.":
                "In service, check the fixture and recovery plan before retrying.",0,NULL);
            button(REHEARSE,"Next label",140,PRIMARY);
        }
    }
    label("Simulation only  /  No device access or saved barcodes",16,true,orange);
}
