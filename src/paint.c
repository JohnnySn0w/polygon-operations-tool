// CPU rasterizer for the Clay commands used by the library. All inputs are
// reviewed kit assets and ASCII UI strings, never user-selected files.
#include "wire.h"
#include "clay.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

Frame frame;
static Size pixels;
static stbtt_fontinfo fonts[2];
static unsigned char font_data[2][256*1024];
typedef struct { int w,h; unsigned char *p; } Image;
static Image art[10];
bool load_photo(int index,const unsigned char *data,int bytes){
    Image *a=&art[index];
    a->p=stbi_load_from_memory(data,bytes,&a->w,&a->h,NULL,4);
    return a->p!=NULL;
}

static void blend(int x,int y,int r,int g,int b,int alpha){
    if((unsigned)x>=(unsigned)pixels.w || (unsigned)y>=(unsigned)pixels.h) return;
    uint8_t *px=frame+4*(y*pixels.w+x);
    px[0]=(r*alpha+px[0]*(255-alpha))/255;
    px[1]=(g*alpha+px[1]*(255-alpha))/255;
    px[2]=(b*alpha+px[2]*(255-alpha))/255;
    px[3]=255;
}
static void rect(int x,int y,int w,int h,int rad,Clay_Color c){
    uint8_t rgba[4]={c.r,c.g,c.b,255};
    for(int j=0;j<h;j++){
        if(c.a==255 && j>=rad && j<h-rad && x>=0 && x+w<=pixels.w && y+j>=0 && y+j<pixels.h){
            uint8_t *dst=frame+4*((y+j)*pixels.w+x);
            for(int i=0;i<w;i++) memcpy(dst+4*i,rgba,4);
            continue;
        }
        for(int i=0;i<w;i++){
            int dx=rad-(i<w/2?i:w-1-i),dy=rad-(j<h/2?j:h-1-j);
            int a=c.a;
            if(dx>0 && dy>0){
                float edge=rad+.5f-sqrtf((dx-.5f)*(dx-.5f)+(dy-.5f)*(dy-.5f));
                if(edge<=0) continue;
                if(edge<1) a*=edge;
            }
            blend(x+i,y+j,c.r,c.g,c.b,a);
        }
    }
}
static void line(int x,int y,int u,int v,int thick,Clay_Color c){
    int n=abs(x-u)+abs(y-v)+1;
    for(int t=0;t<=n;t++) rect(x+(u-x)*t/n-thick/2,y+(v-y)*t/n-thick/2,thick,thick,thick/2,c);
}
static void picture(int index,int x,int y,int w,int h){
    if(index==3 || index==4){
        Clay_Color blue={0,113,172,255},soft={228,244,253,255};
        float s=smaller(w,h)/135.f;
        int r=roundf(50*s);
        rect(x+w/2-r,y+h/2-r,2*r,2*r,r,soft);
        x+=w/2; y+=h/2;
        if(index==3){
            int a=roundf(32*s),b=roundf(18*s),t=roundf(5*s);
            line(x,y-a,x,y+a,t,blue);
            for(int i=-1;i<=1;i+=2){
                line(x,y+a*i,x+b,y+a*i/2,t,blue);
                line(x+b,y+a*i/2,x-b,y-a*i/2,t,blue);
            }
        }else{
            int pin=roundf(2*s),len=roundf(33*s);
            rect(x-24*s,y-24*s,48*s,48*s,7*s,blue);
            for(int j=-12;j<=12;j+=12){
                rect(x+j*s-pin,y-len,2*pin,2*len,pin,blue);
                rect(x-len,y+j*s-pin,2*len,2*pin,pin,blue);
            }
            rect(x-18*s,y-18*s,36*s,36*s,3*s,soft);
            rect(x-10*s,y-10*s,20*s,20*s,2*s,blue);
        }
        return;
    }
    Image a=art[index];
    float scale=fminf((float)w/a.w,(float)h/a.h);
    int tw=a.w*scale, th=a.h*scale;
    x+=(w-tw)/2; y+=(h-th)/2;
    for(int j=0;j<th;j++) for(int i=0;i<tw;i++){
        int color[4]={0};
        for(int sy=0;sy<3;sy++) for(int sx=0;sx<3;sx++){
            int cx=(i*6+2*sx+1)*a.w/(6*tw), cy=(j*6+2*sy+1)*a.h/(6*th);
            for(int k=0;k<4;k++) color[k]+=a.p[4*(cy*a.w+cx)+k];
        }
        blend(x+i,y+j,color[0]/9,color[1]/9,color[2]/9,color[3]/9);
    }
}

static float text_run(const char *s,int n,int id,float size,int x,int y,Clay_Color c,bool draw){
    stbtt_fontinfo *f=&fonts[id];
    float scale=stbtt_ScaleForMappingEmToPixels(f,size), pen=0;
    for(int j=0;j<n;j++){
        int adv,cp=(unsigned char)s[j];
        stbtt_GetCodepointHMetrics(f,cp,&adv,NULL);
        if(draw && cp!=' '){
            int w,h,ox,oy;
            unsigned char *p=stbtt_GetCodepointBitmap(f,scale,scale,cp,&w,&h,&ox,&oy);
            if(p){
                for(int v=0;v<h;v++) for(int u=0;u<w;u++)
                    blend(x+(int)(pen+.5f)+ox+u,y+size+oy+v,c.r,c.g,c.b,p[v*w+u]);
                stbtt_FreeBitmap(p,NULL);
            }
        }
        pen+=adv*scale;
    }
    return pen;
}
static Clay_Dimensions measure(Clay_StringSlice s,Clay_TextElementConfig *c,void *unused){
    (void)unused;
    return (Clay_Dimensions){ceilf(text_run(s.chars,s.length,c->fontId,c->fontSize,0,0,c->textColor,false)), ceilf(c->fontSize*1.3f)};
}
void paint_init(void){
    const char *path[]={"assets/Brandon_txt_reg.otf","assets/Brandon_txt_bld.otf"};
    for(int i=0;i<2;i++){
        FILE *f=fopen(path[i],"rb");
        if(!f || !fread(font_data[i],1,sizeof(font_data[i]),f) || !stbtt_InitFont(&fonts[i],font_data[i],0)){
            fprintf(stderr,"Cannot load %s\n",path[i]); exit(1);
        }
        fclose(f);
    }
    const char *images[]={"assets/polygon.png","assets/bridge.png","assets/iaq_plus.png"};
    for(int i=0;i<3;i++){
        art[i].p=stbi_load(images[i],&art[i].w,&art[i].h,NULL,4);
        if(!art[i].p){ fprintf(stderr,"Cannot load %s\n",images[i]); exit(1); }
    }
    Clay_SetMeasureTextFunction(measure,NULL);
}
void paint(Clay_RenderCommandArray list,View view){
    pixels=view.pixels;
    float sx=(float)pixels.w/view.layout.w, sy=(float)pixels.h/view.layout.h;
    for(int j=0;j<list.length;j++){
        Clay_RenderCommand cmd=list.internalArray[j];
        Clay_BoundingBox b=cmd.boundingBox;
        int x=roundf(b.x*sx), y=roundf(b.y*sy);
        int w=roundf((b.x+b.width)*sx)-x, h=roundf((b.y+b.height)*sy)-y;
        if(cmd.commandType==CLAY_RENDER_COMMAND_TYPE_RECTANGLE){
            Clay_RectangleRenderData d=cmd.renderData.rectangle;
            rect(x,y,w,h,roundf(d.cornerRadius.topLeft*sx),d.backgroundColor);
        }else if(cmd.commandType==CLAY_RENDER_COMMAND_TYPE_TEXT){
            Clay_TextRenderData t=cmd.renderData.text;
            text_run(t.stringContents.chars,t.stringContents.length,t.fontId,t.fontSize*sx,x,y,t.textColor,true);
        }else if(cmd.commandType==CLAY_RENDER_COMMAND_TYPE_IMAGE){
            picture(*(const int *)cmd.renderData.image.imageData,x,y,w,h);
        }
    }
}
int snapshot(const char *path){
    return stbi_write_png(path,pixels.w,pixels.h,4,frame,pixels.w*4);
}
