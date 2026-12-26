// One line of text in a Mac font, for the GDI calls in gdi.h. Separate from main.c, whose macros
// (A, B, C...) clash with the system headers.
#include <CoreText/CoreText.h>
#include "text.h"
static CTFontRef make_font(const TextFont*f){
 static struct {TextFont key;CTFontRef font;} cache[8];static unsigned next;
 for(int i=0;i<8;i++)if(cache[i].font&&!memcmp(&cache[i].key,f,sizeof*f))return cache[i].font;
 CFStringRef face=CFStringCreateWithCString(NULL,f->face[0]?f->face:"Arial",kCFStringEncodingWindowsLatin1);
 CTFontRef font=CTFontCreateWithName(face,100,NULL);CFRelease(face);
 // GDI: a negative height is that of the letters, a positive one that of the whole line, 0 a default.
 double size=f->height<0?-f->height:f->height?f->height*100/(CTFontGetAscent(font)+CTFontGetDescent(font)):13;
 CTFontSymbolicTraits traits=(f->weight>=600?kCTFontTraitBold:0)|(f->italic?kCTFontTraitItalic:0);
 CTFontRef styled=CTFontCreateCopyWithSymbolicTraits(font,size,NULL,traits,kCTFontTraitBold|kCTFontTraitItalic);
 if(!styled)styled=CTFontCreateCopyWithAttributes(font,size,NULL,NULL);
 CFRelease(font);
 unsigned slot=next++%8;if(cache[slot].font)CFRelease(cache[slot].font);
 cache[slot].key=*f;cache[slot].font=styled;return styled;
}
// Measures, and with `out` also draws the coverage (0 to 255) of each pixel, top row first.
TextSize text_line(const TextFont*f,const char*s,int len,unsigned char*out,int w,int h){
 CTFontRef font=make_font(f);
 TextSize size={0,(int)ceil(CTFontGetAscent(font)),0};size.height=size.ascent+(int)ceil(CTFontGetDescent(font));
 CFStringRef string=CFStringCreateWithBytes(NULL,(const UInt8*)s,len,kCFStringEncodingWindowsLatin1,false);
 if(!string)return size;
 const void*keys[]={kCTFontAttributeName,kCTForegroundColorFromContextAttributeName},*values[]={font,kCFBooleanTrue};
 CFDictionaryRef attributes=CFDictionaryCreate(NULL,keys,values,2,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
 CFAttributedStringRef text=CFAttributedStringCreate(NULL,string,attributes);
 CTLineRef line=CTLineCreateWithAttributedString(text);
 size.width=(int)ceil(CTLineGetTypographicBounds(line,NULL,NULL,NULL));
 if(out&&w>0&&h>0){
  CGColorSpaceRef gray=CGColorSpaceCreateDeviceGray();
  memset(out,0,(size_t)w*h);
  CGContextRef context=CGBitmapContextCreate(out,w,h,8,w,gray,kCGImageAlphaNone);
  if(context){
   CGContextSetGrayFillColor(context,1,1);CGContextSetTextPosition(context,0,h-size.ascent);
   CTLineDraw(line,context);CGContextRelease(context);
  }
  CGColorSpaceRelease(gray);
 }
 CFRelease(line);CFRelease(text);CFRelease(attributes);CFRelease(string);
 return size;
}
