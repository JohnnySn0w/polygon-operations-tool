#pragma once
#include <stdint.h>
#include <stddef.h>

enum { HIDE=2, ALERT=4, HAND=8, PAINT=16, SCAN_USB=32, FIND_CUBE=64, CHECK_KIT=128,
       TEXT_MODE=256, PORT_COMMAND=512, WATCH_CHILD=1024 };
enum { START=1, CLICK, MOVE, USB, HOME, TAB, ENTER, BACK, RESIZE, CUBE_EVENT, KIT_EVENT,
       TEXT_EVENT, ERASE_CHAR, PORT_EVENT, STOP, CHILD_POLL };
enum { STM=1, NORDIC=2, FTDI=4, FAILED=8, DFU=16, USB_FAMILIES=STM|NORDIC|FTDI|DFU };
enum { CUBE_MISSING, CUBE_INSTALLED, CUBE_PORTABLE, CUBE_CUSTOM, CUBE_BAD_PATH };
enum { DFU_IDLE, DFU_BUSY, DFU_NONE, DFU_SINGLE, DFU_MULTIPLE, DFU_ERROR, DFU_UNKNOWN, DFU_TIMEOUT, DFU_STALE };
typedef struct {
    int32_t source, state, count;
    char version[16], index[12], serial[40];
} DfuReport;
enum { KIT_IDLE, KIT_BUSY, KIT_GOOD, KIT_CHANGED, KIT_MISSING, KIT_INVALID, KIT_UNAVAILABLE };
typedef struct { int32_t state, checked, errors; char path[68]; } KitReport;
// Only a short terminal command crosses the return pipe, after any frame.
enum { PORT_LIST=1, PORT_NEXT, PORT_OPEN, PORT_WRITE, PORT_CLOSE };
enum { PORT_EMPTY, PORT_READY, PORT_LIVE, PORT_ERROR, PORT_LOST, PORT_DATA, PORT_CLOSED };
typedef struct { int32_t kind, length; char data[72]; } PortMessage;

// Keep the software frame below 16 MiB even on a 4K external display.
enum { MAX_W=2560, MAX_H=1600 };
typedef struct { int32_t w,h; } Size;
typedef struct { Size pixels,layout; } View;
static inline size_t frame_bytes(Size s){return (size_t)s.w*s.h*4;}
static inline float smaller(float a,float b){return a<b?a:b;}
static inline float larger(float a,float b){return a>b?a:b;}
static inline Size initial_size(int w,int h){
    float width=w*.80f, height=h*.84f;
    return (Size){smaller(width,height*1.95f),smaller(height,width*1.45f)};
}
static inline View viewport(int w,int h,float dpi){
    // Lay out at a readable size, preserving the exact output aspect ratio.
    // High density affects text size, independently of the transfer cap.
    int tall=w<h*.86f;
    float fit=smaller(w/(tall?844.f:960.f),h/(tall?1100.f:676.f));
    float scale=smaller(fit,larger(dpi,smaller(w/1340.f,h/790.f)));
    float sample=smaller(1,smaller(MAX_W/(float)w,MAX_H/(float)h));
    return (View){{larger(1,w*sample+.5f),larger(1,h*sample+.5f)},
                  {w/scale+.5f,h/scale+.5f}};
}

// Both targets are little-endian. Send one request then wait for one reply.
typedef struct { int32_t event, x, y, devices, tray; View view; union { DfuReport cube; KitReport kit; PortMessage port; }; } Request;
typedef struct { uint32_t flags; } Reply;
typedef uint8_t Frame[MAX_W*MAX_H*4];

static inline int classify(unsigned v, unsigned p) {
    if(v==0x0483 && p==0x5740) return STM;
    if(v==0x0483 && p==0xdf11) return DFU;
    if(v==0x1915 && (p==0x521f || p==0xc00a)) return NORDIC;
    if(v==0x0403 && p==0x6001) return FTDI;
    return 0;
}
