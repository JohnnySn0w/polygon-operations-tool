// Included by launcher.c. All terminal text stays in a bounded, in-memory buffer.
enum { LIST_PORTS=CONSOLE+1, NEXT_PORT, CONNECT_PORT, RETURN_DEMO, DISCONNECT_PORT,
       SEND_LINE, ENDING, CLEAR_OUTPUT, OLDER_OUTPUT, NEWER_OUTPUT };
enum { HISTORY=128, COLUMNS=54 };
static PortMessage outgoing;
static int terminal_origin;
static struct {
    bool demo, pending, last_cr, rejected;
    int port_state, count, ending, offset, used, column;
    char name[40], input[43], lines[HISTORY][COLUMNS+1];
} console;
static const char *terminators[]={"\r","\n","\r\n",""};
static const char *ending_names[]={"CR","LF","CR + LF","Raw"};

static void terminal_newline(void){
    if(console.used==HISTORY){
        memmove(console.lines,console.lines+1,sizeof(console.lines)-sizeof(console.lines[0]));
        console.used--;
    }
    console.lines[console.used++][0]=0;
    console.column=0;
    if(console.offset && console.offset<console.used-1) console.offset++;
}
static void terminal_append(const char *data,int n){
    if(!console.used) terminal_newline();
    for(int i=0;i<n;i++){
        unsigned char c=data[i];
        bool pair=console.last_cr && c=='\n';
        console.last_cr=c=='\r';
        if(pair) continue;
        if(c=='\r' || c=='\n'){terminal_newline();continue;}
        if(c<32 || c>126) continue;
        if(console.column==COLUMNS) terminal_newline();
        char *line=console.lines[console.used-1];
        line[console.column++]=c;
        line[console.column]=0;
    }
}
static void terminal_print(const char *s){terminal_append(s,strlen(s));}
static void console_demo(void){
    memset(&console,0,sizeof(console));
    console.demo=true;
    terminal_print("Demo commands: help, status, version\r\n");
}
static bool can_type(void){return console.demo || console.port_state==PORT_LIVE;}
static int port_action(int kind){
    if(ui.simulation || ui.testing) return 0;
    outgoing=(PortMessage){.kind=kind};
    if(kind==PORT_OPEN) strcpy(outgoing.data,console.name);
    if(kind==PORT_WRITE){
        snprintf(outgoing.data,sizeof(outgoing.data),"%s%s",console.input,terminators[console.ending]);
        outgoing.length=strlen(outgoing.data);
    }
    console.pending=true;
    return PORT_COMMAND;
}
static void port_response(PortMessage p){
    if(ui.page!=CONSOLE || console.demo || ui.simulation) return;
    if(p.kind==PORT_DATA){
        if(console.port_state==PORT_LIVE && p.length>0 && p.length<=(int)sizeof(p.data))
            terminal_append(p.data,p.length);
        return;
    }
    console.pending=false;
    if(p.kind==PORT_LIVE && console.port_state==PORT_LIVE) return;
    console.port_state=p.kind;
    if(p.kind==PORT_READY || p.kind==PORT_LIVE || p.kind==PORT_ERROR){
        snprintf(console.name,sizeof(console.name),"%.39s",p.data);
        console.count=p.length;
    }
    if(p.kind==PORT_LIVE) terminal_print("Port open. Input is sent only on Send or Enter.\r\n");
    if(p.kind==PORT_LOST){
        memset(console.input,0,sizeof(console.input));
        terminal_print("\r\nConnection lost. Check the unit before retrying.");
    }
}
static int visible_lines(void){return smaller(28,(view.layout.h-434)/22);}
static int console_action(int id){
    if(id==CONSOLE && ui.page!=CONSOLE){
        terminal_origin=ui.page==SERIAL_SETUP?SERIAL_SETUP:LIBRARY;
        console_demo(); ui.page=CONSOLE;
    }else if(ui.page==CONSOLE && !console.pending){
        if(id==LIST_PORTS && !ui.simulation && !ui.testing && console.port_state!=PORT_LIVE){
            memset(&console,0,sizeof(console));
            return port_action(PORT_LIST);
        }
        if(id==RETURN_DEMO && console.port_state!=PORT_LIVE) console_demo();
        if(id==NEXT_PORT && console.count>1 && (console.port_state==PORT_READY || console.port_state==PORT_ERROR))
            return port_action(PORT_NEXT);
        if(id==CONNECT_PORT && console.port_state==PORT_READY) return port_action(PORT_OPEN);
        if(id==DISCONNECT_PORT && console.port_state==PORT_LIVE){
            memset(&console,0,sizeof(console));
            return port_action(PORT_CLOSE);
        }
        if(id==ENDING) console.ending=(console.ending+1)%4;
        if(id==CLEAR_OUTPUT){
            memset(console.lines,0,sizeof(console.lines));
            memset(console.input,0,sizeof(console.input));
            console.rejected=false;
            console.used=console.column=console.offset=0;
            console.last_cr=false;
        }
        if(id==OLDER_OUTPUT) console.offset=larger(0,smaller(console.used-visible_lines(),console.offset+5));
        if(id==NEWER_OUTPUT) console.offset=larger(0,console.offset-5);
        if(id==SEND_LINE && can_type()){
            if(console.rejected) return 0;
            int flags=0;
            console.offset=0;
            if(console.demo){
                terminal_print("> "); terminal_print(console.input); terminal_print("\r\n");
                const char *reply=!strcmp(console.input,"status")?"Demo link up  /  ADR on  /  Interval 15 min":
                    !strcmp(console.input,"version")?"Demo enLink 7.17  /  915H":
                    !strcmp(console.input,"help")?"Commands: status, version, help":"Unknown demo command. Type help.";
                terminal_print(reply); terminal_print("\r\n");
            }else if(console.input[0] || console.ending!=3) flags=port_action(PORT_WRITE);
            memset(console.input,0,sizeof(console.input));
            return flags;
        }
    }
    return 0;
}
static void console_view(void){
    bool live=console.port_state==PORT_LIVE;
    const char *state=console.demo?"Demo  /  No port open":console.pending?"Checking port...":
        live?"Connected":console.port_state==PORT_LOST?"Link lost":console.port_state==PORT_CLOSED?"Disconnected":
        console.port_state==PORT_READY?"Selected port":console.port_state==PORT_ERROR?"Cannot open port":"No serial ports";
    CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(38)},.childAlignment=MIDDLE,.childGap=10}}){
        label(state,18,true,live?green:console.demo?brand:sub);
        if(!console.demo && console.name[0]) label(console.name,17,true,ink);
        spacer();
        if(live) button(DISCONNECT_PORT,"Disconnect",124,PRIMARY);
        else if(!ui.simulation && !console.pending){
            if(!console.demo) button(RETURN_DEMO,"Demo",78,PLAIN);
            button(LIST_PORTS,console.demo?"List ports":"Refresh",110,SECONDARY);
            if(console.count>1) button(NEXT_PORT,"Next port",110,SECONDARY);
            if(console.port_state==PORT_READY) button(CONNECT_PORT,"Connect",110,PRIMARY);
        }
    }
    int visible=visible_lines();
    int end=console.used-console.offset;
    CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.padding=CLAY_PADDING_ALL(18),DOWN},
                  .backgroundColor=ink,.cornerRadius=CLAY_CORNER_RADIUS(12)}){
        if(!console.used && !can_type()) label(console.port_state==PORT_ERROR?
            "Check access and close other serial applications.":"Select the intended port before connecting.",17,false,paper);
        for(int i=larger(0,end-visible);i<end;i++) label(console.lines[i][0]?console.lines[i]:" ",16,false,paper);
    }
    CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(42)},.childAlignment=MIDDLE,.childGap=8}}){
        label("115200  /  8N1",16,true,sub);
        spacer();
        if(console.offset) label("Earlier output",15,true,orange);
        if(end>visible) button(OLDER_OUTPUT,"Older",88,SECONDARY);
        if(console.offset) button(NEWER_OUTPUT,"Newer",88,SECONDARY);
        if(console.used || console.input[0] || console.rejected) button(CLEAR_OUTPUT,"Clear",88,SECONDARY);
    }
    if(can_type()){
        CLAY_AUTO_ID({.layout={.sizing={GROW,FIX(48)},.childAlignment=MIDDLE,.childGap=10}}){
            CLAY_AUTO_ID({.layout={.sizing={GROW,GROW},.padding={14,14,0,0},.childAlignment=MIDDLE},
                          .backgroundColor=paper,.cornerRadius=CLAY_CORNER_RADIUS(9)}){
                label(console.input[0]?console.input:"Type a command here",17,false,console.input[0]?ink:sub);
            }
            button(ENDING,ending_names[console.ending],94,SECONDARY);
            button(SEND_LINE,"Send",96,PRIMARY);
        }
    }
    if(!console.demo || console.rejected) label(console.rejected?"Input rejected. Clear and retype up to 42 printable ASCII characters.":
          live?"Live port. Commands may change the unit. Avoid entering keys. Leaving closes the port.":
          "Check the device label and port. Connecting may reset some boards.",16,true,live||console.rejected?orange:sub);
}
