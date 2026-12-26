// One line of text drawn by GDI, for the calls in gdi.h. Static/text.c is the same for macOS.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include "../text.h"
static HDC dc;
static HFONT make_font(const TextFont*f){
 static struct {TextFont key;HFONT font;} cache[8];static unsigned next;
 for(int i=0;i<8;i++)if(cache[i].font&&!memcmp(&cache[i].key,f,sizeof*f))return cache[i].font;
 // The game's own height means the same to GDI. Gray edges, not ClearType: the text ends up in textures.
 LOGFONTW want={.lfHeight=f->height?f->height:-13,.lfWeight=f->weight,.lfItalic=f->italic!=0,.lfCharSet=DEFAULT_CHARSET,.lfQuality=ANTIALIASED_QUALITY};
 MultiByteToWideChar(1252,0,f->face[0]?f->face:"Arial",-1,want.lfFaceName,LF_FACESIZE);want.lfFaceName[LF_FACESIZE-1]=0;
 HFONT font=CreateFontIndirectW(&want);
 unsigned slot=next++%8;if(cache[slot].font){SelectObject(dc,GetStockObject(SYSTEM_FONT));DeleteObject(cache[slot].font);}
 cache[slot].key=*f;cache[slot].font=font;return font;
}
// Measures, and with `out` also draws the coverage (0 to 255) of each pixel, top row first.
TextSize text_line(const TextFont*f,const char*s,int len,unsigned char*out,int w,int h){
 if(!dc)dc=CreateCompatibleDC(NULL);
 SelectObject(dc,make_font(f));
 TEXTMETRICW metric={0};GetTextMetricsW(dc,&metric);
 TextSize size={0,metric.tmAscent,metric.tmHeight};
 wchar_t*text=malloc(((size_t)len+1)*sizeof*text);if(!text)return size;
 int n=len>0?MultiByteToWideChar(1252,0,s,len,text,len):0;
 SIZE extent={0};if(n)GetTextExtentPoint32W(dc,text,n,&extent);
 size.width=extent.cx;
 if(out&&w>0&&h>0){
  memset(out,0,(size_t)w*h);
  BITMAPINFO info={.bmiHeader={.biSize=sizeof info.bmiHeader,.biWidth=w,.biHeight=-h,.biPlanes=1,.biBitCount=32}};
  unsigned char*pixels=NULL;HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
  if(bitmap){
   HGDIOBJ old=SelectObject(dc,bitmap);
   memset(pixels,0,(size_t)w*h*4);SetTextColor(dc,0xffffff);SetBkMode(dc,TRANSPARENT);
   ExtTextOutW(dc,0,0,0,NULL,text,n,NULL);GdiFlush();
   for(size_t i=0;i<(size_t)w*h;i++)out[i]=pixels[i*4+1];
   SelectObject(dc,old);DeleteObject(bitmap);
  }
 }
 free(text);return size;
}
