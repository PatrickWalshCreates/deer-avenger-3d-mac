#pragma once
typedef struct {int height,weight,italic;char face[32];} TextFont;
typedef struct {int width,ascent,height;} TextSize;
extern TextSize text_line(const TextFont*,const char*,int len,unsigned char*out,int w,int h);
